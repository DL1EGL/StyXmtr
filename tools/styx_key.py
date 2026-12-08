"""Issue and check StyXmtr registration keys by hand.

Like LogRunner's ``tools/license_tool.py``, but for ``PT1-`` keys:
bound to a callsign, without expiry. Version 2 carries
``"app": "styxmtr"`` in the signed JSON - without it the key is not valid
in StyXmtr (otherwise a renamed LogRunner key would unlock it). Signing uses the same
secret key as LogRunner's licenses - it stays with the issuer and is
**never in the repository**.

    python tools/styx_key.py issue --call DL1ABC --name "Vorname" \
        --secret-file <folder>/license_signing_key.hex
    python tools/styx_key.py show PT1-...

The shared license server (LogRunner ``server/license``) issues the
keys itself after the confirmation mail, at
https://logrunner.dl1egl.de/lizenz/?app=styxmtr; this tool is the way
without a server.
"""

from __future__ import annotations

import argparse
import base64
import datetime as dt
import json
import secrets
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT.parent / "LogRunner" / "src"))

from logrunner import ed25519  # noqa: E402

PREFIX = "PT1-"
APP_ID = "styxmtr"
PUBLIC_KEY = bytes.fromhex("514ce182c6d10a5e794bbbd500863b40b380b5c15f1fde063e57b0bf839ae2c8")


def _b64(data: bytes) -> str:
    return base64.urlsafe_b64encode(data).decode("ascii").rstrip("=")


def _unb64(text: str) -> bytes:
    return base64.urlsafe_b64decode(text + "=" * (-len(text) % 4))


def issue(call: str, name: str, secret: bytes, issued: dt.date) -> str:
    payload = {"v": 2, "app": APP_ID, "id": "PT-" + secrets.token_hex(4).upper(),
               "call": call.strip().upper(), "name": name, "iss": issued.isoformat()}
    raw = json.dumps(payload, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    return PREFIX + _b64(raw) + "." + _b64(ed25519.sign(secret, raw))


def show(text: str, public: bytes = PUBLIC_KEY) -> dict:
    compact = "".join(text.split())
    if not compact.upper().startswith(PREFIX):
        raise ValueError("kein StyXmtr-Schluessel")
    payload, _, signature = compact[len(PREFIX):].partition(".")
    raw = _unb64(payload)
    if not ed25519.verify(public, raw, _unb64(signature)):
        raise ValueError("Unterschrift ungueltig")
    data = json.loads(raw)
    if data.get("app") != APP_ID:
        raise ValueError(f"Schluessel fuer eine andere Anwendung ({data.get('app', 'ohne app')})")
    return data


def main() -> int:
    parser = argparse.ArgumentParser(description="StyXmtr-Schluessel ausstellen und pruefen")
    sub = parser.add_subparsers(dest="command", required=True)
    a = sub.add_parser("issue", help="einen Schluessel ausstellen")
    a.add_argument("--call", required=True)
    a.add_argument("--name", default="")
    a.add_argument("--secret-file", required=True, help="geheimer Schluessel als Hex (32 Byte)")
    a.add_argument("--date", help="Ausstellungstag JJJJ-MM-TT (Vorgabe: heute)")
    s = sub.add_parser("show", help="einen Schluessel pruefen und anzeigen")
    s.add_argument("key")
    s.add_argument("--public-hex", help="anderer oeffentlicher Schluessel (Tests)")
    args = parser.parse_args()
    if args.command == "issue":
        secret = bytes.fromhex(Path(args.secret_file).read_text(encoding="ascii").strip())
        if ed25519.public_key(secret) != PUBLIC_KEY:
            print("Hinweis: Dieser geheime Schluessel gehoert nicht zum eingebauten oeffentlichen - "
                  "StyXmtr wird damit ausgestellte Schluessel ablehnen.", file=sys.stderr)
        day = dt.date.fromisoformat(args.date) if args.date else dt.date.today()
        print(issue(args.call, args.name, secret, day))
        return 0
    public = bytes.fromhex(args.public_hex) if args.public_hex else PUBLIC_KEY
    try:
        print(json.dumps(show(args.key, public), ensure_ascii=False, indent=1))
    except ValueError as exc:
        print(f"ungueltig: {exc}", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
