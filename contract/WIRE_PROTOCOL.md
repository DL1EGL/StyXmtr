# The wire protocol between LogRunner and the rig service

Version 1, as of 12 November 2026. The reference is the Python implementation in LogRunner, which is not part of this repository: one module for the format (`pluto_wire`), one for the service and one for the client. This description records what the C++ service has to reproduce. The bytes for every case are in [wire_examples.json](wire_examples.json); they were produced with LogRunner's own `pluto_wire`.

## Framing

Every message has a fixed frame:

```
4 bytes header length (big endian, unsigned)
4 bytes data length (big endian, unsigned)
header: JSON, UTF-8
data: all blobs, one after the other
```

- The header lists the length of every blob under `"blobs"`, in order. Without blobs it is `[]`.
- Header and data together are at most 64 MiB (`MAX_MESSAGE_BYTES`). Anything larger is an error, not a message.
- Python writes the JSON compactly (`separators=(",", ":")`, `ensure_ascii=False`) and in the order in which the keys were created. A reader must not rely on any order. A writer should use the same form so that it can be checked against the examples: first the fields of the request, then `id`, then packed values, `blobs` last.
- The `blobs` must add up to exactly the data length; otherwise the message counts as broken.

## Values

JSON carries the structure, bytes travel alongside as blobs. A value refers to its blob by number.

| Python | On the wire | Note |
|---|---|---|
| `None`, `bool`, `int`, `float`, `str` | as in JSON | `int` can exceed 2^32, for example frequencies in Hz. In C++, therefore `int64` |
| `bytes` | `{"$b": n}` | n = number of the blob |
| `list` | JSON list | |
| `tuple` | `{"$t": [...]}` | |
| `dict` with text keys, none starting with `$` | JSON object | |
| any other `dict` | `{"$d": [[k, v], ...]}` | also text keys starting with `$`, see `reply_dict_dollar_key` |
| numpy array | `{"$nd": n, "dt": "<f4", "sh": [3]}` | `dt` is the numpy type code with byte order, `sh` the shape. The values lie C-contiguous in the blob |
| numpy scalar | plain number | |
| dataclass, NamedTuple | `{"$o": {field: value, ...}}` | For dataclasses, all public properties as well (`Sweep.low_hz` and others). The other side receives an object with attributes, not a type |

An object with exactly one key `$b`, `$t`, `$d` or `$o` is always a packed value. `$nd` is recognized by the key `$nd`. Which records occur is listed in [api.json](api.json) under `records`.

## Messages

**To the service** go requests. Each has an `op` and, if it expects a reply, an `id` that the client counts up.

| `op` | Fields | Reply |
|---|---|---|
| `hello` | `token`, `id` | `{"pid": …}`, on the network also `version` and `net: true`. Always the first message |
| `create` | `allow_tx`, `sweeps`, `config` (packed) | as for `names` |
| `calibrate` | `config` and `options` (`seconds`, `runs`, `gains_db`), both packed | the report of the receive calibration, about 30 s later. Instead of `create`: refused while the session holds a rig, and on a shared rig. The service stores nothing. Since StyXmtr 0.8.4b6, not in the Python service |
| `names` | | `{"methods": [...], "attrs": [...]}` |
| `call` | `name`, `args` (list), `kw` (object) | the return value |
| `get` | `name` | the value of the attribute. A method is an error |
| `audio_open` | `rate` | `{"handle": n, "tx_rate": n}` |
| `audio` | `h`, `name` (`read_rx`, `write_tx`, `close`), `args` | bytes, a count or `null` |
| `threads` | | thread name → CPU seconds |
| `ping` | | `true` |
| `files` | | list of `{"name", "size", "mtime"}` of the multimedia beacon |
| `file` | `name`, `offset`, `size` | bytes, at most 32 KiB per request |
| `shutdown` | | `true`, after that the session ends |
| `ack` | no `id` | none. Acknowledges a sweep (network only) |

The service refuses names starting with `_`. What `call` and `get` allow is listed in [api.json](api.json).

**Transmit audio without acknowledgement:** On the network the client sends `write_tx` with `"nr": true` instead of an `id`. The service handles such requests at once and in the order they arrive on the wire, without replying. Errors only go to the log, once per kind. Only `audio`/`write_tx` may come this way.

**From the service** come replies and events:

- Reply: `{"id": n, "ok": value}` or `{"id": n, "err": {"type", "original", "message"}}`.
- Waterfall event: `{"ev": "sweep", "data": Sweep}` without `id`.
- Calibration event: `{"ev": "calibration", "text"}`, the progress of a running `calibrate`.
- Log event: `{"ev": "log", "name", "level", "msg"}`. `level` is the number from Python's `logging`.

**Errors:** `type` is the first type in the inheritance chain that is listed in `PASSED_EXCEPTIONS`: `RigError`, `RigRefused`, `ValueError`, `TypeError`, `KeyError`, `IndexError`, `AttributeError`, `NotImplementedError`, `RuntimeError`, `TimeoutError`. If there is none, the error keeps its own name, and the client turns it into a `RigError` with "original: message". For `KeyError`, `message` is the first argument without quotation marks.

## Sequence and timing

**In its own process** (LogRunner starts the service):

1. The first line on stdin is the key. After that the service never reads stdin again. On Windows, a thread blocking on stdin stopped DLLs from loading in the child process.
2. The service listens on `127.0.0.1`, on a free port, and writes `PORT <n>` to stdout.
3. Exactly one connection. If none arrives within 30 s (`ACCEPT_TIMEOUT_S`), it exits. When the connection ends, it closes the device, which releases the PTT, and exits.

**On the network** (`--net`, default `0.0.0.0:52100`):

- The key comes from the file `pluto-service/schluessel.txt` in the LogRunner folder (`resolve_home()`, usually `~/LogRunner`) and is created on the first start. `--token-file` names a different file. The comparison runs in constant time.
- Wrong key: an error reply "Schlüssel passt nicht" ("key does not match"; the C++ service writes "Schluessel passt nicht"), then the service hangs up.
- One session at a time. A new caller with a valid key takes over, and the old one is disconnected. The service waits at most 30 s for the device to be handed back (`TAKEOVER_WAIT_S`). A caller has 10 s for `hello` (`HELLO_TIMEOUT_S`).
- Heartbeat: the client sends a `ping` at least every 0.5 s (`PING_EVERY_S`). After 2 s of silence the service releases the PTT, once per silence (`PTT_WATCHDOG_S`). After 15 s of silence the link counts as dead (`LINK_TIMEOUT_S`).
- At most 2 unacknowledged sweeps in flight (`NET_SWEEP_CREDITS`). Waiting sweeps expire; the newest always counts. At most 3 wait (`SWEEP_BACKLOG`).
- Announced over mDNS as `_plutotrx._tcp.local.` with the properties `version` and `host`.

**In both cases:**

- `TCP_NODELAY` on, on the network also `SO_KEEPALIVE`.
- Requests run in a pool of 8 threads (`WORKERS`), because `read_rx` waits up to 100 ms and a PTT must still get through. Everything outgoing goes through a single writer thread: replies and events first, sweeps only when there is room.
- The reader thread handles `ack`, `nr` requests and `shutdown` itself, without the pool.

## What else the C++ service has to observe

- An event that cannot be packed is dropped. A reply that cannot be packed becomes an error reply.
- `config` in `create` is the dictionary from `Config.to_dict()` of the Python version. Unknown keys are skipped, as in `Config.from_dict`.
- The shapes of the replies of all reading methods are listed in [api.json](api.json) under `shapes`. They were measured on a running fake rig.
