"""Writes src/app/models/catalog.json: the models of the transcription that
StyXmtr downloads on request (Transcriber, app/model_download.h), with address,
size and SHA-256 of every file.

    python -I tools/make_model_catalog.py

Whisper and Silero come from the Hugging Face repositories of whisper.cpp,
pinned to a revision; the files here must be exactly those (checked against
the hashes Hugging Face reports). The Opus-MT models are the exports of
tools/export_opus_mt.py in ../deps/opus-mt, published as assets of the release
models-1 on github.com/DL1EGL/StyxMTR, named opus-mt-<pair>-<file>.
"""

import hashlib
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DEPS = ROOT.parent / "deps"
WHISPER = DEPS / "whisper.cpp-1.9.6" / "models"
OPUS = DEPS / "opus-mt"
OUT = ROOT / "src" / "app" / "models" / "catalog.json"

HF_WHISPER = "https://huggingface.co/ggerganov/whisper.cpp/resolve/5359861c739e955e79d9a303bcbc70fb988958b1/"
HF_VAD = "https://huggingface.co/ggml-org/whisper-vad/resolve/9ffd54a1e1ee413ddf265af9913beaf518d1639b/"
RELEASE = "https://github.com/DL1EGL/StyXmtr/releases/download/models-1/"
OPUS_FILES = ("encoder.onnx", "decoder.onnx", "source.spm", "target.spm", "vocab.json", "model.json")
# Per target language the pairs that lead there (Dutch through English).
TARGETS = {
    "de": ("en-de", "fr-de", "it-de", "es-de", "nl-en"),
    "en": ("de-en", "fr-en", "it-en", "es-en", "nl-en"),
}


def entry(path: Path, rel: str, url: str) -> dict:
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    return {"path": rel, "url": url, "size": path.stat().st_size, "sha256": digest}


def main() -> None:
    vad = entry(WHISPER / "ggml-silero-v6.2.0.bin", "ggml-silero-v6.2.0.bin", HF_VAD + "ggml-silero-v6.2.0.bin")
    packs = []
    for pid, name in (("turbo", "ggml-large-v3-turbo-q5_0.bin"), ("small", "ggml-small-q5_1.bin")):
        packs.append({"id": pid, "files": [entry(WHISPER / name, name, HF_WHISPER + name), vad]})
    pairs = {}
    for target, ways in TARGETS.items():
        files = []
        for pair in ways:
            for f in OPUS_FILES:
                files.append(entry(OPUS / pair / f, f"opus-mt/{pair}/{f}", f"{RELEASE}opus-mt-{pair}-{f}"))
            pairs[pair] = True
        packs.append({"id": "translate-" + target, "files": files})
    OUT.write_text(json.dumps({"version": 1, "packs": packs}, indent=1) + "\n", encoding="utf-8")
    for p in packs:
        print(p["id"], round(sum(f["size"] for f in p["files"]) / 1e6), "MB", len(p["files"]), "Dateien")


if __name__ == "__main__":
    main()
