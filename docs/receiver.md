# Empfänger: Aufbau und Bedienung

Diese Seite beschreibt Variante A mit eingebautem Akku (LiPo-Flachakku 3,7 V,
3000 mAh). Wie man ihn auf Lochraster baut und ins Gehäuse setzt, steht in
[bauanleitung-empfaenger.md](bauanleitung-empfaenger.md). Variante B
ohne Akku, versorgt aus einem AA-Wechselpack über USB-C, steht in
[receiver-usb.md](receiver-usb.md).

## Verdrahtung (Prototyp auf Seeed XIAO ESP32-S3)

| XIAO-Pin | GPIO | Anschluss |
| --- | --- | --- |
| D0 | 1 | Akkuspannung über Spannungsteiler 2 × 100 kΩ (Akku+ → 100k → D0 → 100k → GND) |
| D1 | 2 | Lichtleiste vorne (8 × WS2812B), Daten-Eingang über 330 Ω |
| D2 | 3 | LED hinten (WS2812B), Daten-Eingang über 330 Ω |
| D3 | 4 | Taster gegen GND |
| D4 | 5 | OLED SDA |
| D5 | 6 | OLED SCL |
| D6 | 43 | Drehschalter Bit 1 |
| D7 | 44 | Drehschalter Bit 2 |
| D9 | 8 | Drehschalter Bit 4 |
| D10 | 9 | Drehschalter Bit 8 |
| 5V | – | 5-V-Ausgang des Mini-Boosts hinter der TP4056-Ladeplatine (versorgt XIAO und LEDs) |
| GND | – | gemeinsame Masse |

Der Drehschalter ist ein 16-stelliger Hex-Kodierschalter mit Real-Code
(Stellungen 0 bis F, Ausgänge 1, 2, 4, 8 und ein gemeinsamer Anschluss C).
C kommt an GND, die vier Ausgänge direkt an die Pins; die Pull-ups sind im
ESP32 eingeschaltet. Stellung 0 ist Nummer 1, Stellung F ist Nummer 16. Am
besten die Skala am Gehäuse gleich mit 1 bis 16 beschriften.

Die Antenne kommt an die u.FL-Buchse des XIAO. Die Pinbelegung steht auch in
`src/receiver/pins.h`; die Zahl der LEDs vorne (8) wird dort eingestellt. Das
OLED ist um 180° gedreht eingebaut (Pins unten), die Firmware dreht das Bild.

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

- **Drehschalter:** stellt die Nummer 1 bis 16 ein. Die neue Nummer gilt
  0,3 s nach dem Drehen und wird sofort an die Bridge gemeldet.
- **Kurz drücken:** Helligkeit vorne wechseln (niedrig, mittel, hoch).
- **1,5 s halten:** Nummer wählen. Die Nummer blinkt; kurz drücken zählt
  hoch (nach 16 wieder 1), erneut 1,5 s halten speichert. Ohne Eingabe
  bricht die Auswahl nach 10 s ab. Das braucht man nur noch ohne
  Drehschalter.
- **Kameras 17 bis 48:** Der Empfänger zählt immer 1 bis 16 an seiner
  Station. Ist er an eine zweite Station am selben Mischer gekoppelt (Bank 2),
  zeigt er 16 mehr an: Schalterstellung 3 = Kamera 19.

### Drehschalter und Nummer aus der Weboberfläche

Es gilt immer die letzte Änderung:

- Wird der Schalter gedreht, übernimmt der Empfänger dessen Nummer.
- Wird die Nummer aus der Weboberfläche oder per Konsole geändert (z. B.
  „Ersetzt Nr. X“ beim Tausch im Betrieb), bleibt diese Nummer, auch nach
  Aus- und Einschalten, bis jemand den Schalter dreht. Das Display zeigt
  dann rechts „Schalter auf N“, damit man den Unterschied sieht.
- Wurde der Schalter im ausgeschalteten Zustand gedreht, gilt beim
  Einschalten die Schalterstellung.

Empfänger ohne Drehschalter: in der Konsole `dial off`. Sonst lesen die
offenen Eingänge Stellung 0 und der Empfänger nimmt Nummer 1.

## Funkkanal

Der Empfänger sucht den Kanal der Bridge selbst: Hört er 3 s nichts, prüft
er die Kanäle 1 bis 13 nacheinander und bleibt auf dem ersten, auf dem
Pakete seiner Station ankommen. Den Kanal merkt er sich für den nächsten
Start.

## Pairing

Ein neuer Empfänger gehört zu keiner Station und zeigt „KOPPELN“. An der
Station im Menü *Pairing starten* wählen, dann am Empfänger den Knopf **5 s halten**.
Ablauf und Anzeigen in [station.md](station.md#pairing).

## Serielle Konsole (115200 Baud)

```
info              Firmware, MAC, Nummer, Netz, Kanal, Paketstatistik
pair              Pairing starten (wie Knopf 5 s halten)
unpair            Station vergessen
id 5              Nummer setzen (0 = keine)
network 1         Netz-ID von Hand (normalerweise per Pairing)
key <32 hex>      Schlüssel von Hand (Bridge: `show` zeigt ihn)
preview on|off    vorne auch Preview (grün) zeigen
power battery|pack  Variante A (Akku) oder B (AA-Pack, siehe receiver-usb.md)
packtime 300      Variante B: erwartete Pack-Laufzeit in Minuten
dial on|off       Drehschalter benutzen (Standard on); `on` übernimmt sofort die Stellung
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
unpair 5                            Empfänger vergisst diese Station
pair / pair stop                    Pairing-Fenster öffnen (60 s) / schließen
```

Statt der Nummer geht bei `identify`, `renumber` und `brightness` auch die
MAC-Adresse. Zwei Empfänger mit derselben Nummer werden in `receivers` als
„DUPLICATE NUMBER“ markiert.

## Tally im Betrieb tauschen

Fällt ein Empfänger aus (Akku leer, defekt), ein Ersatzgerät einschalten.
Ist es noch nicht mit dieser Station gekoppelt, zuerst koppeln (Menü *Pairing starten*,
Empfängerknopf 5 s). Den Funkkanal findet es selbst. Dann eine der drei Wege:

- **Weboberfläche:** Ein Ersatzgerät ohne Nummer erscheint oben unter
  **Empfänger** als „Neues Gerät ohne Nummer“ mit Knöpfen „Ersetzt Nr. X“
  für jede Nummer, für die gerade kein Gerät online ist (die Nummer des
  gerade ausgefallenen Geräts steht vorne). Ein Klick, und das Ersatzgerät
  zeigt sofort das Tally dieser Kamera. Ist das alte Gerät noch an, verliert
  es seine Nummer. Jede Nummer lässt sich außerdem direkt in der Spalte
  „Nr.“ ändern; doppelte Nummern werden rot markiert.
- **Am Gerät:** Drehschalter auf die Nummer stellen (1 bis 16), oder
  Taste 1,5 s halten, Nummer wählen, 1,5 s halten.
- **Bridge-Konsole:** `replace 4 <mac>`.

Ein Ersatzgerät, das schon eine Nummer hat, zeigt einfach dieses Tally;
dann in der Spalte „Nr.“ umstellen.

## Strombedarf

Das Ziel von 12 h mit einer 3000-mAh-Zelle erlaubt im Schnitt etwa 250 mA.
Der ESP32 braucht mit ständig aktivem Empfang rund 100 mA. Die Lichtleiste
(8 LEDs) in Rot braucht bei voller Helligkeit grob 8 × 20 mA = 160 mA, bei
mittlerer Stufe (96/255) etwa 60 mA, solange die Kamera auf Sendung ist. Das ist eine Schätzung; der
echte Verbrauch wird beim Hardwaretest gemessen.
