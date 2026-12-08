"""StyXmtr transmits via QO-100 - ONLY with the operator's approval.

Talks to a StyXmtr service (on the PC: localhost, or on the Pi).
Listening and guard use the functions of the path checker
(AdalmPluto: plutotrx/pathcheck/safety.py) via `band_snapshot`:

* listen: 5 s the window +-3 kHz around the channel, averaged; occupied if a
  500 Hz sub-band stands 2 dB above the local noise.
* tune:   tuning tone; every 0.25 s the guard compares the **peak** of the
          own signal with the peak of the beacon (averaged over ~2 s) and
          switches off as soon as it is higher than --max-vs-beacon-db
          (path checker: -3 dB; a comparison of the total power underestimated
          a tone by 15 dB).
* rade:   RADE V1 with a speech sample, the same guard; the own
          receiver is supposed to lock onto the own downlink.

Without --send it only opens, listens and reports - nothing is transmitted.
"""
import argparse
import json
import sys
import time
import wave
from collections import deque

# LogRunner and AdalmPluto live next to this repository.
from pathlib import Path  # noqa: E402

_SIBLINGS = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(_SIBLINGS / "LogRunner" / "src"))
sys.path.insert(0, str(_SIBLINGS / "AdalmPluto"))
from logrunner.cat.pluto_remote import RemoteTrx  # noqa: E402
from plutotrx.pathcheck import safety  # noqa: E402

p = argparse.ArgumentParser()
p.add_argument("--address", required=True)
p.add_argument("--token-file", required=True)
p.add_argument("--config", required=True)
p.add_argument("--freq", type=float, required=True, help="Dial im Downlink in Hz, USB")
p.add_argument("--power-limit-dbm", type=float, required=True,
               help="die vom Nutzer genannte Obergrenze; muss tx_power_dbm_limit der Konfiguration sein")
p.add_argument("--pct", type=float, default=25.0, help="Regler fuer Leistung und Tune-Leistung")
p.add_argument("--full", action="store_true", help="ueber 40 % erlaubt - nur mit genannter fester Leistung")
p.add_argument("--phase", choices=["listen", "tune", "rade"], default="listen")
p.add_argument("--seconds", type=float, default=5.0)
p.add_argument("--max-vs-beacon-db", type=float, default=-3.0, help="Spitze gegen Spitze der Bake")
p.add_argument("--speech", default="", help="WAV 16 kHz mono fuer RADE")
p.add_argument("--after-s", type=float, default=6.0, help="RADE: so lange nach dem Loslassen weiter hoeren")
p.add_argument("--send", action="store_true")
p.add_argument("--iq", default="", help="RADE: Empfang als I/Q aufnehmen (Pfad ohne Endung), dazu <Pfad>.timeline.json")
a = p.parse_args()

cfg = json.load(open(a.config, encoding="utf-8"))
limit = float(cfg.get("tx_power_dbm_limit", 0.0))
if abs(limit - a.power_limit_dbm) > 0.01:
    sys.exit(f"Abbruch: tx_power_dbm_limit der Konfiguration ist {limit} dBm, genannt {a.power_limit_dbm} dBm")
if not 0.0 <= a.pct <= 100.0:
    sys.exit("Abbruch: der Regler geht von 0 bis 100 %")
if a.pct > 40.0 and not a.full:
    sys.exit("Abbruch: mehr als 40 % nur mit --full (Traeger bei 40 % war mit 0 dBm schon auf Bakenhoehe)")
max_vs = min(a.max_vs_beacon_db, safety.HARD_LIMIT_VS_BEACON_DB)
host, port = a.address.rsplit(":", 1)
token = open(a.token_file, encoding="utf-8").read().strip()
trx = RemoteTrx(cfg, allow_tx=a.send, address=(host, int(port)), token=token)
centre = a.freq + safety.CHANNEL_HZ / 2.0  # USB: the channel lies above the dial
bin_hz = float(cfg.get("rx_sample_rate_hz", 768000.0)) / 8192.0


def listen(seconds: float) -> float | None:
    frames = []
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        frames.append(trx.band_snapshot(centre, 2 * safety.CHANNEL_HZ))
        time.sleep(0.2)
    return safety.subband_excess_db(frames, bin_hz)


own_frames: deque = deque(maxlen=8)
beacon_frames: deque = deque(maxlen=8)


def own_vs_beacon() -> float | None:
    """Peak against peak, over the last ~2 s (like the path checker)."""
    own_frames.append(trx.band_snapshot(centre, safety.CHANNEL_HZ))
    bake = trx.beacon_downlink_hz
    if bake is not None:
        beacon_frames.append(trx.band_snapshot(bake, safety.BEACON_WIDTH_HZ))
    if len(own_frames) < 4:
        return None
    return safety.power_vs_beacon_db(list(own_frames), list(beacon_frames))


def watch(seconds: float, label: str, step=None) -> float | None:
    """Let the transmission run, check every 0.25 s; returns the highest value."""
    worst = None
    t0 = time.monotonic()
    last_print = -1.0
    while time.monotonic() - t0 < seconds:
        if step is not None:
            step(time.monotonic() - t0)
        time.sleep(0.25)
        level = own_vs_beacon()
        if level is not None and (worst is None or level > worst):
            worst = level
        t = time.monotonic() - t0
        if t - last_print >= 1.0:
            last_print = t
            m = trx.tx_meter()
            print(f"  {t:4.1f} s {label}: Spitze eigen gegen Bake "
                  f"{'-' if level is None else f'{level:+.1f} dB'}, Aussteuerung {m.get('peak', 0):.2f}, "
                  f"{m.get('power_dbm', 0):.1f} dBm")
        if level is not None and level > max_vs:
            print(f"  ZU STARK ({level:+.1f} dB > {max_vs:+.1f} dB gegen die Bake) - sofort aus")
            break
        if not trx.beacon_locked:
            print("  Bake verloren - aus")
            break
    return worst


try:
    trx.open()
    trx.set_frequency(int(a.freq))
    print("geoeffnet:", trx.describe)
    t0 = time.monotonic()
    while not trx.beacon_locked and time.monotonic() - t0 < 30:
        time.sleep(0.5)
    print("Bake eingerastet:", trx.beacon_locked, " Versatz", round(trx.beacon_offset_hz, 1))
    if not trx.beacon_locked:
        sys.exit("Abbruch: ohne eingerastete Bake kein Vergleich - es wird nicht gesendet")
    excess = listen(safety.LISTEN_S)
    verdict = safety.listen_verdict([excess], 2.0)
    print("Hoeren 5 s:", f"{excess:+.2f} dB ueber dem Rauschen" if excess is not None else "keine Messung",
          "-", verdict or "frei")
    if verdict:
        sys.exit("Abbruch: " + verdict)
    trx.set_tx("rf_power", a.pct)
    trx.set_tx("tx_tune_power", a.pct)
    print(f"Leistung bei {a.pct:.0f} %: {trx.tx_power_dbm_now():.1f} dBm (Obergrenze {limit} dBm), "
          f"Waechter bei {max_vs:+.1f} dB gegen die Bake")
    if not a.send or a.phase == "listen":
        print("Nur gehoert - nichts gesendet.")
        sys.exit(0)

    if a.phase == "tune":
        trx.set_tx("tx_tune", True)
        try:
            worst = watch(a.seconds, "Tune")
        finally:
            trx.set_tx("tx_tune", False)
        st = trx.stream_status()
        print(f"Tune aus. Hoechste Spitze eigen gegen Bake {worst} dB; Luecken Pluto "
              f"{st.get('tx_gaps_device')}, Uebergabe {st.get('tx_gaps_feed')}, Unterlaeufe {st.get('tx_underflows')}")

    if a.phase == "rade":
        with wave.open(a.speech) as w:
            assert w.getframerate() == 16000 and w.getnchannels() == 1 and w.getsampwidth() == 2
            pcm = w.readframes(w.getnframes())
        trx.set_rig_mode("RADE")
        state = {"pos": 0, "due": time.monotonic(), "syncs": 0, "polls": 0}
        timeline: list[dict] = []

        def mark(event: str, **extra) -> None:
            timeline.append({"t": time.monotonic(), "event": event, **extra})

        if a.iq:
            mark("iq_start", file=trx._call("start_iq_recording", a.iq, "RADE-EOO-Untersuchung"))
            time.sleep(1.0)

        # Like a microphone: its own thread at a 20 ms pace, first the speech,
        # then silence until release. Previously watch() fed only
        # every ~0.35 s with 100 ms lead - the handover ran dry every round
        # (28 gaps per pass), and before the end-of-over frame there was
        # a pause in which the receiver lost lock.
        import threading

        stop_feed = threading.Event()
        silence = bytes(640)

        def feeder() -> None:
            # Only once actually transmitting: before that the rig discards the speech.
            t_wait = time.monotonic()
            while not trx.read_state().tx and time.monotonic() - t_wait < 3.0 and not stop_feed.is_set():
                time.sleep(0.01)
            mark("tx_seen")
            due = time.monotonic()
            while not stop_feed.is_set():
                while due <= time.monotonic() + 0.1:
                    if state["pos"] < len(pcm):
                        chunk = pcm[state["pos"] : state["pos"] + 640]
                        state["pos"] += 640
                        if state["pos"] >= len(pcm):
                            mark("speech_done")
                    else:
                        chunk = silence
                    trx.submit_tx_audio(chunk, 16000)
                    due += 0.02
                time.sleep(0.005)

        def poll(_t: float) -> None:
            if int(_t * 2) != state.get("tick"):
                state["tick"] = int(_t * 2)
                r = trx.rade_status()
                mark("status", **r)
                state["polls"] += 1
                state["syncs"] += bool(r.get("sync"))

        mark("ptt_on")
        trx.set_ptt(True)
        feed_thread = threading.Thread(target=feeder, daemon=True)
        feed_thread.start()
        try:
            # Speech, lead-in and 0.3 s of silence, then release.
            worst = watch(len(pcm) / 32000.0 + 0.6, "RADE", poll)
        finally:
            mark("ptt_release", fed_s=state["pos"] / 32000.0)
            trx.set_ptt(False)
            stop_feed.set()
            feed_thread.join(timeout=2.0)
        # Keep listening: in RADE reception lags by the beacon correction
        # (1.5 x measurement time + 0.25 s), plus satellite and TX buffer.
        first_sync = None
        t_off = time.monotonic()
        while time.monotonic() - t_off < a.after_s:
            r = trx.rade_status()
            tx_now = trx.read_state().tx
            mark("status", tx=tx_now, **r)
            state["polls"] += 1
            if r.get("sync"):
                state["syncs"] += 1
            print(f"  +{time.monotonic() - t_off:3.1f} s nach dem Loslassen: sync {r.get('sync')}, "
                  f"SNR {r.get('snr_db')}, Ablage {r.get('freq_offset_hz')} Hz, EOO {r.get('eoo_count')}, "
                  f"sendet {trx.read_state().tx}")
            time.sleep(0.5)
        if a.iq:
            trx._call("stop_iq_recording")
            mark("iq_stop", stream=trx.stream_status())
            with open(a.iq + ".timeline.json", "w", encoding="utf-8") as tl:
                json.dump(timeline, tl, indent=1, default=str)
        r = trx.rade_status()
        print(f"RADE: eigener Empfaenger eingerastet in {state['syncs']} von {state['polls']} Abfragen, "
              f"zuletzt {r}; hoechste Spitze eigen gegen Bake {worst} dB")
        trx.set_rig_mode("USB")
finally:
    try:
        trx.set_tx("tx_tune", False)
        trx.set_ptt(False)
    except Exception:
        pass
    trx.close()
