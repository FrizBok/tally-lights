# Empfänger: Aufbau und Bedienung

## Verdrahtung (Prototyp auf Seeed XIAO ESP32-S3)

| XIAO-Pin | GPIO | Anschluss |
| --- | --- | --- |
| D0 | 1 | Akkuspannung über Spannungsteiler 2 × 100 kΩ (Akku+ → 100k → D0 → 100k → GND) |
| D1 | 2 | LED-Ring vorne (WS2812B), Daten-Eingang über 330 Ω |
| D2 | 3 | LED hinten (WS2812B), Daten-Eingang über 330 Ω |
| D3 | 4 | Taster gegen GND |
| D4 | 5 | OLED SDA |
| D5 | 6 | OLED SCL |
| 5V | – | 5-V-Ausgang des Lade-/Boostmoduls (versorgt XIAO und LEDs) |
| GND | – | gemeinsame Masse |

Die Antenne kommt an die u.FL-Buchse des XIAO. Die Pinbelegung steht auch in
`src/receiver/pins.h`; Ringgröße (12 oder 16 LEDs) wird dort eingestellt.

## Anzeige

| Lage | Vorne | Hinten (LED) | Display |
| --- | --- | --- | --- |
| Program | rot | rot | Nummer, „PGM“ |
| Preview | aus (per `preview on` grün) | grün | Nummer, „PVW“ |
| aus | aus | aus | Nummer |
| kein Funk seit 2 s | aus | blau blinkend | „KEIN FUNK“ |
| Bridge ohne Mischer | aus | gelb blinkend | „MISCHER?“ |
| Identifizieren | weiß blinkend | weiß blinkend | – |

Unten im Display stehen Akkustand und Empfangsstärke.

## Bedienung am Gerät

- **Kurz drücken:** Helligkeit vorne wechseln (niedrig, mittel, hoch).
- **1,5 s halten:** Nummer wählen. Die Nummer blinkt; kurz drücken zählt
  hoch (nach 40 wieder 1), erneut 1,5 s halten speichert. Ohne Eingabe
  bricht die Auswahl nach 10 s ab.

## Funkkanal

Der Empfänger sucht den Kanal der Bridge selbst: Hört er 3 s nichts, prüft
er die Kanäle 1 bis 13 nacheinander und bleibt auf dem ersten, auf dem
Pakete seines Netzes ankommen. Den Kanal merkt er sich für den nächsten
Start. Einzustellen ist nur die Netz-ID, falls nicht 1.

## Serielle Konsole (115200 Baud)

```
info              Firmware, MAC, Nummer, Netz, Kanal, Paketstatistik
id 5              Nummer setzen (0 = keine)
network 1         Netz-ID, muss zur Bridge passen
preview on|off    vorne auch Preview (grün) zeigen
```

## Von der Bridge aus

In der Bridge-Konsole:

```
receivers               alle gehörten Empfänger mit Akku und Signal
identify 5              Empfänger mit Nummer 5 blinkt 5 s weiß
renumber 5 7            Empfänger mit Nummer 5 bekommt Nummer 7
brightness 5 200        Helligkeit vorne setzen (0-255)
```

Zwei Empfänger mit derselben Nummer werden in `receivers` als
„DUPLICATE NUMBER“ markiert.

## Strombedarf

Das Ziel von 12 h mit einer 3000-mAh-Zelle erlaubt im Schnitt etwa 250 mA.
Der ESP32 braucht mit ständig aktivem Empfang rund 100 mA. Ein 16er-Ring in
Rot bei mittlerer Helligkeit (96/255) liegt grob bei 16 × 20 mA × 0,38 ≈
120 mA, solange die Kamera auf Sendung ist. Das ist eine Schätzung; der
echte Verbrauch wird beim Hardwaretest gemessen.
