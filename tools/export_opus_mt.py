"""Export an Opus-MT model (Helsinki-NLP, Marian) for the translation of the
transcription: two ONNX graphs for ONNX Runtime plus the tokenizer files.

    python -I tools/export_opus_mt.py fr-de [en-de ...] [--out DIR] [--fp32]

Needs torch, transformers, onnx and onnxruntime (only here, not in the program).
The models come from the Hugging Face cache or are downloaded once.

Written per pair into DIR/<src>-<dst>/ (default ../deps/opus-mt):
  encoder.onnx   input_ids, attention_mask -> hidden
  decoder.onnx   input_ids (the prefix so far), hidden, attention_mask
                 -> log probabilities of the next token
  source.spm, target.spm, vocab.json   as in the model
  model.json     the ids the program needs (pad, eos, unk, start)
Without --fp32 the weights are int8 (dynamic quantisation): a quarter of the
size, the text stayed the same in the test sentences.
"""

import argparse
import json
import shutil
import sys
from pathlib import Path

import torch
from transformers import MarianMTModel, MarianTokenizer


class Encoder(torch.nn.Module):
    def __init__(self, model):
        super().__init__()
        self.encoder = model.get_encoder()

    def forward(self, input_ids, attention_mask):
        return self.encoder(input_ids=input_ids, attention_mask=attention_mask).last_hidden_state


class Decoder(torch.nn.Module):
    """The whole prefix each step: no cache, the sentences are short."""

    def __init__(self, model):
        super().__init__()
        self.decoder = model.get_decoder()
        self.lm_head = model.lm_head
        self.register_buffer("bias", model.final_logits_bias)

    def forward(self, input_ids, hidden, attention_mask):
        out = self.decoder(input_ids=input_ids, encoder_hidden_states=hidden,
                           encoder_attention_mask=attention_mask).last_hidden_state
        logits = self.lm_head(out[:, -1, :]) + self.bias
        return torch.log_softmax(logits, dim=-1)


def export(pair: str, out: Path, fp32: bool) -> None:
    name = f"Helsinki-NLP/opus-mt-{pair}"
    tok = MarianTokenizer.from_pretrained(name)
    model = MarianMTModel.from_pretrained(name).eval()
    target = out / pair
    target.mkdir(parents=True, exist_ok=True)
    raw = target / "raw"
    raw.mkdir(exist_ok=True)

    ids = tok(["Bonjour, ici Delta Lima un."], return_tensors="pt")
    with torch.no_grad():
        hidden = Encoder(model)(ids.input_ids, ids.attention_mask)
        torch.onnx.export(Encoder(model), (ids.input_ids, ids.attention_mask), raw / "encoder.onnx",
                          input_names=["input_ids", "attention_mask"], output_names=["hidden"],
                          dynamic_axes={"input_ids": {0: "b", 1: "s"}, "attention_mask": {0: "b", 1: "s"},
                                        "hidden": {0: "b", 1: "s"}},
                          opset_version=17, dynamo=False)
        prefix = torch.tensor([[model.config.decoder_start_token_id, 5, 6]])
        torch.onnx.export(Decoder(model), (prefix, hidden, ids.attention_mask), raw / "decoder.onnx",
                          input_names=["input_ids", "hidden", "attention_mask"], output_names=["logprobs"],
                          dynamic_axes={"input_ids": {0: "b", 1: "t"}, "hidden": {0: "b", 1: "s"},
                                        "attention_mask": {0: "b", 1: "s"}, "logprobs": {0: "b"}},
                          opset_version=17, dynamo=False)
    for part in ("encoder", "decoder"):
        if fp32:
            shutil.copy(raw / f"{part}.onnx", target / f"{part}.onnx")
        else:
            from onnxruntime.quantization import QuantType, quantize_dynamic
            quantize_dynamic(raw / f"{part}.onnx", target / f"{part}.onnx", weight_type=QuantType.QInt8)
    shutil.rmtree(raw)

    files = Path(tok.vocab_file).parent if hasattr(tok, "vocab_file") else None
    tok.save_pretrained(target / "tok")
    for f in ("source.spm", "target.spm", "vocab.json"):
        shutil.copy(target / "tok" / f, target / f)
    shutil.rmtree(target / "tok")
    del files
    c = model.config
    meta = {"pair": pair, "source": name, "pad": c.pad_token_id, "eos": c.eos_token_id,
            "unk": tok.unk_token_id, "start": c.decoder_start_token_id, "vocab": c.vocab_size,
            "int8": not fp32}
    (target / "model.json").write_text(json.dumps(meta, indent=1) + "\n", encoding="utf-8")
    size = sum(f.stat().st_size for f in target.iterdir()) / 1e6
    print(f"{pair}: {size:.0f} MB in {target}")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("pairs", nargs="+")
    ap.add_argument("--out", type=Path, default=Path(__file__).resolve().parents[2] / "deps" / "opus-mt")
    ap.add_argument("--fp32", action="store_true")
    a = ap.parse_args()
    for pair in a.pairs:
        export(pair, a.out, a.fp32)
    return 0


if __name__ == "__main__":
    sys.exit(main())
