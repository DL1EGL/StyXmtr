# CW-Keyer (ESP32-S3)

Stufe 1 der CW-Tastung (10.10.2026). Der Keyer läuft ganz im ESP32: Paddles
lesen, Iambic A/B, Handtaste oder Bug, Mithörton. StyXmtr (und später LogRunner) bekommt über USB
die Flanken mit Zeitstempel und stellt den Keyer ein. Ohne PC arbeitet er als
Übungsoszillator mit der zuletzt gespeicherten Einstellung.

## Board

ESP32-S3 DevKitC-1. Angeschlossen wird die Buchse **USB** (natives USB, meldet
sich als `303A:1001`), nicht **UART**.

## Verdrahtung

| GPIO | Funktion | Anschluss |
|---|---|---|
| 4 | Punkt-Paddle / Handtaste | Kontakt gegen GND (interner Pull-up) |
| 5 | Strich-Paddle | Kontakt gegen GND (interner Pull-up) |
| 6 | Mithörton | Sigma-Delta: 1 kΩ in Reihe, 100 nF gegen GND, dann 10 µF zum Kopfhörer bzw. Verstärkereingang |
| 7 | Tastausgang (optional) | high = Taste unten; über 1 kΩ an die Basis eines NPN (z. B. BC547), Kollektor an KEY |

Klinke der Taste: Spitze = Punkt (GPIO4), Ring = Strich (GPIO5), Hülse = GND.
Eine Handtaste kommt an Spitze und Hülse; Betriebsart *Handtaste* wählen.

Der Tiefpass am Mithörton (≈1,6 kHz) glättet die 312-kHz-Bitfolge des
Sigma-Delta-Ausgangs zu einem Sinus. Für Ohrhörer mit niedriger Impedanz einen
kleinen Verstärker (z. B. PAM8302 oder einen Kopfhörerverstärker) dazwischen.

## Zeitverhalten

* Takt-Interrupt alle 50 µs: Paddles, Keyer, Mithörton in einem Schritt.
* Entprellen ohne Latenz: die erste Flanke gilt sofort, danach 3 ms taub.
* Mithörton mit 4 ms sin²-Flanken, folgt der Taste um höchstens 50 µs.
* Elemente werden ab dem Ende des vorigen geplant, nicht ab dem Takt.

## Bauen

```
%USERPROFILE%\.platformio\penv\Scripts\pio.exe run -d firmware\cwkeyer -t upload
```

Das Protokoll steht in `src/protocol.h`. StyXmtr bindet die Datei direkt ein
(`src/device/cwkeyer.cpp`). In LogRunner ist sie in
`src/logrunner/cwkey/protocol.py` gespiegelt, dort vergleicht
`tests/test_cwkey_protocol.py` beide.
