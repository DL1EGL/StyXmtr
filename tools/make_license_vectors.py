"""Reference values for registration.

With LogRunner's ed25519.py (pure Python) and a **test** key pair
- never the real signing key: signatures over random
messages, tampered variants and complete PT1 keys.
``tests/tst_core.cpp`` checks them with the C++ version.

    "../LogRunner/.venv/Scripts/python.exe" tools/make_license_vectors.py
"""

from __future__ import annotations

import base64
import hashlib
import json
import random
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT.parent / "LogRunner" / "src"))

from logrunner import ed25519  # noqa: E402

OUT = ROOT / "tests" / "data" / "license_vectors.json"
SECRET = hashlib.sha256(b"StyxMTR Test-Schluessel, nie fuer echte Schluessel").digest()


def b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode("ascii").rstrip("=")


def key(payload: dict, prefix: str = "PT1-") -> str:
    raw = json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    return prefix + b64(raw) + "." + b64(ed25519.sign(SECRET, raw))


def styx(**fields) -> dict:
    """Version 2: the application is part of the signed JSON."""
    return {"v": 2, "app": "styxmtr", **fields}


def main() -> int:
    rng = random.Random(4711)
    public = ed25519.public_key(SECRET)
    signatures = []
    for length in (0, 1, 3, 31, 32, 33, 64, 100, 257):
        message = bytes(rng.randrange(256) for _ in range(length))
        sig = ed25519.sign(SECRET, message)
        assert ed25519.verify(public, message, sig)
        bad_sig = bytearray(sig)
        bad_sig[rng.randrange(64)] ^= 1 << rng.randrange(8)
        bad_msg = bytearray(message or b"\x00")
        bad_msg[rng.randrange(len(bad_msg))] ^= 0x10
        signatures.append({
            "message": message.hex(), "signature": sig.hex(),
            "bad_signature": bytes(bad_sig).hex(), "bad_message": bytes(bad_msg).hex(),
            "bad_signature_ok": ed25519.verify(public, message, bytes(bad_sig)),
        })
    # RFC 8032, test 1 (empty message).
    rfc_secret = bytes.fromhex("9d61b19deffd5a60ba844af492ec2cc44449c5697b326919703bac031cae7f60")
    rfc = {
        "public": ed25519.public_key(rfc_secret).hex(),
        "signature": ed25519.sign(rfc_secret, b"").hex(),
    }
    good = key(styx(id="PT-0001", call="dl1egl", name="Robert", iss="2026-11-14"))
    logrunner_v1 = {"v": 1, "id": "LR-0001", "call": "DL1EGL", "name": "Robert", "plan": "12m",
                    "iss": "2026-11-14", "exp": "2027-11-14"}
    payload, signature = good[4:].split(".")
    keys = {
        "good": good,
        "spaced": good[:20] + " \n " + good[20:],
        "lower_prefix": "pt1-" + good[4:],
        "wrong_prefix": "LR1-" + good[4:],
        "tampered_payload": "PT1-" + b64(json.loads(json.dumps({"x": 1})).__repr__().encode()) + "." + signature,
        "tampered_signature": "PT1-" + payload + "." + signature[:-2] + ("A" if signature[-2] != "A" else "B") + signature[-1],
        "broken_base64": "PT1-" + payload + ".@@@",
        "incomplete": key(styx(id="PT-0002", iss="2026-11-14")),
        "other_call": key(styx(id="PT-0003", call="DK0XYZ", iss="2026-11-14")),
        # One license server, several applications: only "app" separates, not the prefix.
        "logrunner_key": key(logrunner_v1, "LR1-"),
        "logrunner_renamed": key(logrunner_v1),
        "logrunner_v2_renamed": key({**logrunner_v1, "v": 2, "app": "logrunner"}),
        "without_app": key({"id": "PT-0004", "call": "DL1EGL", "iss": "2026-11-14"}),
    }
    data = {"public": public.hex(), "signatures": signatures, "rfc8032_test1": rfc, "keys": keys}
    OUT.write_text(json.dumps(data, indent=1) + "\n", encoding="utf-8", newline="\n")
    print(f"{OUT} geschrieben; RFC-Schluessel {rfc['public'][:16]}...")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
