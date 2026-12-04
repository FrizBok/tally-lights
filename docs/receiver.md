# Empfänger: Aufbau und Bedienung

Diese Seite beschreibt Variante A mit eingebauter 18650-Zelle. Variante B
ohne Akku, versorgt aus einem AA-Wechselpack über USB-C, steht in
[receiver-usb.md](receiver-usb.md).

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
power battery|pack  Variante A (Akku) oder B (AA-Pack, siehe receiver-usb.md)
packtime 300      Variante B: erwartete Pack-Laufzeit in Minuten
```

## Von der Bridge aus

In der Bridge-Konsole:

```
receivers                           alle gehörten Empfänger mit Akku und Signal
identify 5                          Empfänger mit Nummer 5 blinkt 5 s weiß
renumber 5 7                        Empfänger mit Nummer 5 bekommt Nummer 7
renumber 24:6F:28:AA:00:05 7        Gerät mit dieser MAC bekommt Nummer 7 (0 = keine)
replace 4 24:6F:28:AA:00:05         Gerät übernimmt Nummer 4, ein noch aktives
                                    altes Gerät mit Nummer 4 verliert seine Nummer
brightness 5 200                    Helligkeit vorne setzen (0-255)
```

Statt der Nummer geht bei `identify`, `renumber` und `brightness` auch die
MAC-Adresse. Zwei Empfänger mit derselben Nummer werden in `receivers` als
„DUPLICATE NUMBER“ markiert.

## Tally im Betrieb tauschen

Fällt ein Empfänger aus (Akku leer, defekt), ein Ersatzgerät einschalten.
Es findet den Funkkanal selbst. Dann eine der drei Wege:

- **Weboberfläche:** Ein Ersatzgerät ohne Nummer erscheint oben unter
  **Empfänger** als „Neues Gerät ohne Nummer“ mit Knöpfen „Ersetzt Nr. X“
  für jede Nummer, für die gerade kein Gerät online ist (die Nummer des
  gerade ausgefallenen Geräts steht vorne). Ein Klick, und das Ersatzgerät
  zeigt sofort das Tally dieser Kamera. Ist das alte Gerät noch an, verliert
  es seine Nummer. Jede Nummer lässt sich außerdem direkt in der Spalte
  „Nr.“ ändern; doppelte Nummern werden rot markiert.
- **Am Gerät:** Taste 1,5 s halten, Nummer wählen, 1,5 s halten.
- **Bridge-Konsole:** `replace 4 <mac>`.

Ein Ersatzgerät, das schon eine Nummer hat, zeigt einfach dieses Tally;
dann in der Spalte „Nr.“ umstellen.

## Strombedarf

Das Ziel von 12 h mit einer 3000-mAh-Zelle erlaubt im Schnitt etwa 250 mA.
Der ESP32 braucht mit ständig aktivem Empfang rund 100 mA. Ein 16er-Ring in
Rot bei mittlerer Helligkeit (96/255) liegt grob bei 16 × 20 mA × 0,38 ≈
120 mA, solange die Kamera auf Sendung ist. Das ist eine Schätzung; der
echte Verbrauch wird beim Hardwaretest gemessen.
