# StyXmtr rigctld reference

StyXmtr listens on `127.0.0.1:4532` (enable it under *Settings > Interfaces*
or start with `--rigctld`). It speaks the text protocol of Hamlib's `rigctld`:
one command per line, answers end with `\n`, `RPRT n` reports the result.

| Code | Meaning |
|---|---|
| `RPRT 0` | done |
| `RPRT -1` | unknown name or value out of range |
| `RPRT -6` | the Pluto is not open |
| `RPRT -9` | StyXmtr refused (for example transmit locked with `--no-tx`) |
| `RPRT -11` | not available here or right now |

With a radio of the kind "receiver" there is no transmit range in `\dump_state`, PTT is
refused, and every level, switch and button that only serves transmitting answers
`RPRT -11`.

Short and long forms work alike (`L` = `\set_level`, `l` = `\get_level` and so
on). Names are not case sensitive.

## Commands

| Command | Does |
|---|---|
| `f`, `F <Hz>` | read or set the frequency |
| `m`, `M <mode> <passband>` | Hamlib mode (`USB`, `PKTUSB` ...); the passband is ignored, use `FILTER_WIDTH` |
| `t`, `T 0/1` | PTT; a connection that keyed and drops releases it |
| `v`, `V VFOA/VFOB` | current VFO, select VFO A or B |
| `s`, `S 0/1 <vfo>` | split off or on |
| `i` | transmit frequency, split and XIT included, in the same scale as `f`: on QO-100 the downlink, so subtract 8089.5 MHz for the uplink. `RPRT -11` with a receiver. Read only |
| `l <name>`, `L <name> <value>` | levels and choices, see below |
| `u <name>`, `U <name> 0/1` | switches, see below |
| `j`, `J <Hz>` | RIT offset, −2500 to +2500 Hz |
| `z`, `Z <Hz>` | XIT offset, −2500 to +2500 Hz |
| `n`, `N <Hz>` | tuning step of the knob and of `G UP`/`G DOWN`, 1 Hz to 100 MHz |
| `e`, `E <n>` | memory key used by `G TO_VFO` and `G MEM_STORE` (1 to 50) |
| `\get_memories` | the memory keys that hold a frequency, one line: `1:145500000:USB 3:432100000:FM`, `0` = none |
| `G <op>` | one-shot buttons, see below |
| `\send_voice_mem <n>` | play voice keyer memory M*n*; again on the same memory stops it |
| `\stop_voice_mem` | stop the voice keyer |
| `\rec_voice_mem <n>` | start recording into M*n*; again stops |
| `\load_eq_preset <name>` | load a saved microphone EQ curve |
| `\set_ptt_lease <ms>` | dead-man timer for this connection: 200–10000 ms, 0 = off |
| `\get_ptt_lease` | the timer of this connection |
| `\ptt_alive` | "still holding": extends the timer without touching the rig |
| `\tuned_step <Hz>` | the last `F` was a turn of a VFO knob by this step; at 100 Hz and below StyXmtr shows its fine tuning view |
| `\turn_vfo <Hz> <step>` | a VFO knob was turned to this frequency by this step: like `F` and `\tuned_step` together, but it passes over a gap in the receive range of the radio (Airspy HF+: 31 to 60 MHz). Answers the frequency reached |
| `\dump_controls` | machine-readable list of every level, switch and op |
| `l ?`, `L ?`, `u ?`, `U ?`, `G ?` | names that can be read or set |

## Push-to-talk from a control surface

A key that keys the transmitter while it is held needs a safety net in case
the release never arrives. Set a timer once, then key and keep saying you
are still holding:

```
\set_ptt_lease 1000
T 1
\ptt_alive        (every 300 ms while the key is held)
T 0
```

If neither `\ptt_alive` nor `T 1` arrives within the timer, StyXmtr releases
the PTT, even though the connection is still open. A dropped connection
releases it at once, as before. The timer applies only to the connection that
set it, so WSJT-X on its own connection is not affected.

## Levels (`L` / `l`)

Hamlib names carry Hamlib units: `0..1` across the range of the slider in the
StyXmtr window. StyXmtr names carry the units shown in the window.

### Hamlib names

| Name | Control in StyXmtr | Range in the window | Protocol value |
|---|---|---|---|
| `AF` | Volume | 0–200 % | 0..1 |
| `RF` | RF gain | 0–70 dB | 0..1 |
| `SQL` | Squelch | 0–100 % | 0..1 |
| `NR` | NR level | 0–100 % | 0..1 |
| `AGC` | AGC | off, fast, slow | Hamlib numbers 0, 2, 3 |
| `RFPOWER` | Power | 0–100 % | 0..1 |
| `MICGAIN` | Microphone gain | −20 to +30 dB | 0..1 |
| `COMP` | Compression | 1–10 | 0..1 |
| `VOXDELAY` | VOX delay | 0–2 s | tenths of a second |
| `ANTIVOX` | Anti-VOX | 0–100 % | 0..1 |
| `STRENGTH` | S-meter (read only, needs a locked beacon) | | dB over S9 |

### StyXmtr names

| Name | Control | Values |
|---|---|---|
| `MODE` | Mode | the StyXmtr names, also `USB-D`, `RADE`, `RADE2`, `WFM` |
| `BAND` | Band keys | the band keys of the rig, plus `qo100` (last QO-100 frequency) |
| `FILTER` | Filter | `fil0` `fil1` `fil2` `fil3` |
| `FILTER_WIDTH` | Filter width | 100–20000 Hz, step 50 (the rig limits it per mode) |
| `NR_MODE` | NR | `off` `omlsa` |
| `FM_DEVIATION` | FM deviation | `2500` `5000` |
| `POWER_MAX` | Maximum power | −35 to 0 dBm, step 0.5; applies at the next open |
| `CLIP` | Clipping | 0–10 dB |
| `TBW` | TBW | `wide` `mid` `narrow` |
| `PRESENCE` | Presence | −6 to +10 dB, step 0.5 |
| `HIGHPASS` | High-pass | `0` `100` `150` `200` `250` `300` |
| `RX_MUTE_DEPTH` | Mute depth | 0–100 % |
| `ROGER_PEEP` | Roger peep | `off` `quindar` `cw_id` |
| `ROGER_LEVEL` | Roger peep level | −60 to 0 dB |
| `CW_ID_LEVEL` | CW ID level | −60 to 0 dB |
| `TUNE_SIGNAL` | Tune signal | `sine1000` `twotone` `pulse` `noise` `speech` |
| `TUNE_POWER` | Tune PWR | 0–100 % |
| `VOX_THRESHOLD` | VOX threshold | −70 to 0 dBFS |
| `EQ_LOWCUT` | EQ low cut | 50–300 Hz, step 10 |
| `EQ_1` … `EQ_11` | EQ bands, low to high | −12 to +12 dB, step 0.5 |
| `KEYER_PAUSE` | Voice keyer pause | 1–120 s |
| `KEYER_PLAYING` | Voice keyer memory now playing (read only) | 0 = none, 1–8 |
| `KEYER_RECORDING` | Voice keyer memory now recording (read only) | 0 = none, 1–8 |
| `MEMORY_ACTIVE` | Memory key whose frequency and mode are in use (read only) | 0 = none, 1–50 |
| `AF_SET` | AF set in use, speaker and microphone (read only) | 1 or 2 |
| `SCOPE_MODE` | Scope mode | `center` `fixed` |
| `SCOPE_SPAN` | Span | `s2_5` `s5` `s10` `s25` `s50` `s100` `s250` `s500` `s750` `s1000` (± kHz) |
| `SCOPE_EDGE` | Edges | `edge1` … `edge7` |
| `SCOPE_ZOOM` | Zoom (FIX only; from 2x the spectrum uses a zoom FFT with finer bins) | `1x` `2x` `4x` `8x` `16x` |
| `SCOPE_ZOOM_POS` | Position of the zoomed section within the FIX range | 0–1, step 0.001 |
| `SCOPE_REF` | Reference level | −20 to +40 dB, step 0.5 |
| `SCOPE_RANGE` | Range | 20–90 dB, step 5 |
| `SCOPE_RESOLUTION` | Resolution | `coarse` `mid` `fine` `vfine` |
| `SCOPE_SPEED` | Speed | `fast` `mid` `slow` |
| `SCOPE_WINDOW` | Window | `hann` `blackman_harris` `youssef_touil` `kaiser_bessel` |
| `SCOPE_PEAKS` | Peak | `off` `3` `5` `7` |

Numbers snap to the step of the slider. A value outside the range answers
`RPRT -1` and changes nothing.

## Switches (`U` / `u`)

| Name | Control |
|---|---|
| `NR` (Hamlib) | NR on (OM-LSA) or off |
| `ANF` (Hamlib) | Auto-notch |
| `MUTE` (Hamlib) | AF mute |
| `COMP` (Hamlib) | Compressor |
| `VOX` (Hamlib) | VOX |
| `RIT`, `XIT` (Hamlib) | RIT, XIT |
| `AUTO_RIT` | Auto-RIT |
| `AUTO_VFO` | Auto-VFO: 1 listens, 0 cancels |
| `TX_TUNE` | TX tune (transmits; ends by itself after 90 s) |
| `CLIP_ENV` | Clip on envelope |
| `RX_MUTE` | RX mute while transmitting |
| `MIC_BOOST` | +20 dB microphone boost |
| `MIC_MUTE` | Mic mute |
| `EQ` | Microphone EQ |
| `KEYER_REPEAT` | Voice keyer repeat |
| `ROGER`, `CW_ID` | Roger beep, CW ID; one at a time, refused with VOX, `CW_ID` also without a callsign |
| `QTOC_DECODE` | QTOC-Decode |
| `BEACON_PINNED` | Beacon set by hand (1) or searched automatically (0); read only, `G BEACON_AUTO` goes back to automatic |
| `TX_CAL_RUNNING` | the TX offset calibration is running (1); read only, `G TX_CAL` starts and aborts |

## Buttons (`G`)

| Op | Button |
|---|---|
| `CPY` (Hamlib) | A = B (B takes A) |
| `XCHG` (Hamlib) | A ⇄ B |
| `TOGGLE` (Hamlib) | VFO A or B |
| `UP`, `DOWN` (Hamlib) | one tuning step |
| `BAND_UP`, `BAND_DOWN` (Hamlib) | next band key, wraps around |
| `TO_VFO` (Hamlib) | recall the memory key chosen with `E` |
| `B_TO_A` | B = A (A takes B) |
| `BEACON_AUTO` | beacon back to automatic search |
| `TX_CAL` | start the TX offset calibration (Tune panel, QTOC); while it runs, abort it |
| `TX_CAL_APPLY` | apply the suggested TX offset and start the check run; refused without a result |
| `EQ_FLAT` | EQ flat |
| `MEM_UP`, `MEM_DOWN` | next or previous memory key that holds a frequency, round the list; starts from the key in use, else from the one recalled last |
| `MEM_STORE` | store frequency, mode, filter, NR and squelch on the memory key chosen with `E` (like a long press in the window) |
| `AF_UP`, `AF_DOWN` | volume up or down by 5 %, within 0 to 200 % |
| `AF_SET1`, `AF_SET2` | switch to AF set 1 or 2 (speaker, microphone and their audio settings) |
| `TUNE_SINE`, `TUNE_TWOTONE`, `TUNE_PULSE`, `TUNE_NOISE`, `TUNE_SPEECH` | tune with the 1000 Hz tone, two tones, the pulse tone, noise from 0 to 3000 Hz or speech-shaped noise; if tune already runs with that signal, it stops |

## `\dump_controls`

One line per control, then the ops, then `RPRT 0`:

```
level AF unit 0..200 rw hamlib
level AGC agc off,fast,slow rw hamlib
level BAND choice 2m,70cm,qo100 rw styxmtr
level PRESENCE number -6..10 step 0.5 rw styxmtr
level STRENGTH number -54..60 step 1 ro hamlib
func TX_TUNE bool rw styxmtr
op AF_DOWN,AF_SET1,AF_SET2,AF_UP,B_TO_A,BAND_DOWN,BAND_UP,BEACON_AUTO,CPY,DOWN,EQ_FLAT,MEM_DOWN,MEM_STORE,MEM_UP,TOGGLE,TO_VFO,TUNE_NOISE,TUNE_PULSE,TUNE_SINE,TUNE_SPEECH,TUNE_TWOTONE,TX_CAL,TX_CAL_APPLY,UP,XCHG
RPRT 0
```

Types: `unit` (0..1 across the range), `tenths`, `agc`, `number` (window units
with step), `choice` (keys), `bool`. `ro` is read only.

## MIDI controllers

StyXmtr reads MIDI controllers itself (*Settings > MIDI*, manual section 9.4).
They do not go through port 4532, but they use the same names and ranges as
this document. A MIDI assignment maps one control of the device to one
function.

### Functions

| Function | Does | Fits |
|---|---|---|
| `vfo_dyn` | tune 1, 10, 100 Hz or 1 kHz per detent, by turning speed | encoder, absolute |
| `vfo` | tune one step of its own per detent | encoder, absolute |
| `stepsize:up`, `stepsize:down` | the step of `vfo` ×10 or ÷10, 1 Hz to 100 MHz | button |
| `step:<Hz>` | the step of `vfo`, 1 to 100000000 in powers of ten | button |
| `vfo:A`, `vfo:B` | select VFO A or B | button |
| `offset:RIT`, `offset:XIT` | RIT or XIT offset, ±2500 Hz in 10 Hz | encoder, absolute |
| `switch:<name>` | toggle a switch from the table above, also `SPLIT` | button |
| `level:<name>` | a level or choice from the tables above; a button moves a choice on by one | encoder, absolute (choices also button) |
| `op:<op>` | a button from the table above, except `TO_VFO` and `MEM_STORE` | button |
| `mode:<mode>` | the StyXmtr mode, e.g. `mode:USB-D` | button |
| `memory:1` … `memory:10` | short press recalls, half a second stores frequency, mode, filter, NR and squelch | button |
| `voice:1` … `voice:8` | short press plays, half a second records, next press stops recording | button |
| `voice:stop` | stop the voice keyer | button |
| `mr:1` … `mr:8` | short press switches the memory receiver on or off, half a second stores the VFO in it | button |
| `mr_audio:1` … `mr_audio:8` | hold the audio of the memory receiver or let go; only while it is on | button |
| `mr_recall:1` … `mr_recall:8` | MR > VFO | button |
| `ptt_hold` | transmit while held, at most the maximum transmit time (Settings > Radio, 0 to 15 minutes, factory 5) | button |
| `ptt_toggle` | first press transmits, second receives (like the PTT button); the same maximum transmit time, with 0 StyXmtr's 900 s watchdog | button |

Held buttons repeat: `op:UP`/`op:DOWN` every 0.1 s, `op:AF_UP`/`op:AF_DOWN`
every 0.15 s, `op:MEM_UP`/`op:MEM_DOWN` and `stepsize:*` every 0.4 s,
`op:BAND_UP`/`op:BAND_DOWN` every 0.5 s, all after 0.5 s.

### Types

| Type | Messages |
|---|---|
| `button` | Note on/off, or CC 127 pressed and 0 released (≥ 64 counts as pressed) |
| `absolute` | CC 0..127 or pitch bend 0..16383 across the range; on `vfo`/`vfo_dyn` every change counts as a detent |
| `twos` | relative CC, 1 right, 127 left |
| `offset64` | relative CC, 65 right, 63 left |
| `signbit` | relative CC, 1 right, 65 left |

### Feedback

With an output chosen, StyXmtr sends every 50 ms what has changed since:
buttons the value `on` (127 unless the template says otherwise) or 0 on the
same note or CC and channel, controls their position as CC 0..127 or pitch
bend. A control that moved within the last 300 ms gets nothing back.

### Templates

A template is a JSON file. StyXmtr brings some along; your own live in
`~/StyXmtr/MIDI` (the folder of `StyXmtr.ini`). One with the name of a
bundled template replaces it.

```json
{
  "name": "My console",
  "match": "X-TOUCH MINI",
  "encoder": "twos",
  "on": 1,
  "map": [
    { "function": "vfo_dyn", "cc": 1, "channel": 11 },
    { "function": "level:AF", "cc": 9, "channel": 11, "mode": "absolute" },
    { "function": "switch:NR", "note": 8, "channel": 11 },
    { "function": "level:RFPOWER", "pitch": 0, "channel": 1 }
  ]
}
```

| Field | Meaning |
|---|---|
| `name` | shown in the list; required |
| `match` | part of the device name, any case; with nothing assigned yet, a device whose name contains it gets this template by itself |
| `encoder` | type of CC controls whose entry names no `mode` (default `absolute`) |
| `on` | value that switches an LED on, 1 to 127 (default 127) |
| `map` | the assignments: `function`, one of `note`, `cc` or `pitch`, `channel` 1 to 16 (default 1), optional `mode` |

Without `mode`, a note is a button, pitch bend is absolute, and a CC is a
button when the function only fits a button, otherwise of type `encoder`.
Entries with an unknown function or a type that does not fit are skipped.
Other fields, such as `comment`, are ignored.

## What is not reachable

View settings that only change the window (unit of the S-meter, peak labels,
waveform time base), clicking the beacon in the beacon picture, saving or
deleting EQ presets and memory keys, and the dialogs in *Settings*.
