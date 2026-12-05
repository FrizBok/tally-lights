# Station: Bedienteil, Pairing und Aufbau

Die Station (Bridge, Olimex ESP32-POE-ISO-EA) lässt sich komplett am Gerät
bedienen: ein OLED, ein Dreh-Drück-Rad, ein Pair-Knopf und eine Status-LED.
Die Weboberfläche bleibt für Komfort (Zuordnung der Eingänge, OBS-Passwort),
wird für den Betrieb aber nicht gebraucht.

## Eigenes Funknetz pro Station

Beim ersten Start (und nach `reset`) legt die Station ihr eigenes Netz an:

- zufällige **Netz-ID** (1 bis 65534) und ein zufälliger **16-Byte-Schlüssel**
  aus dem Hardware-Zufallsgenerator,
- den **ruhigsten Funkkanal** von 1, 6 und 11 nach einem WLAN-Scan.

Jedes Funkpaket trägt eine Signatur mit diesem Schlüssel (HMAC-SHA256,
4 Byte, siehe [protocol.md](protocol.md)). Ein Empfänger reagiert nur auf
Pakete seiner Station. Zwei Stationen im selben Saal stören sich also nicht,
auch nicht bei gleicher Netz-ID; auf verschiedenen Kanälen teilen sie sich
zusätzlich nicht die Funkzeit.

Nach einem Kanalwechsel (Menü oder Weboberfläche) finden die Empfänger den
neuen Kanal selbst wieder, nach wenigen Sekunden.

## Pairing

1. An der Station den **Pair-Knopf** drücken (oder Menü → *Pairing starten*,
   Weboberfläche → *Pairing starten*, Konsole `pair`). Die Station ist 60 s
   koppelbar, das OLED zählt herunter, die Status-LED blinkt blau.
2. Am Empfänger den **Knopf 5 s halten** (nach 1,5 s erscheint kurz die
   Nummernwahl, einfach weiter halten). Der Empfänger zeigt „PAIRING, Suche
   Station“, hinten blinkt die LED weiß.
3. Er hört alle Kanäle ab (gut 3 s), nimmt die Station mit dem stärksten
   Signal und fragt dort an. Die Station bestätigt, der Empfänger blinkt
   2 s weiß und zeigt „GEKOPPELT Regie“.
4. Die Station zeigt „Kam 3 gekoppelt“. Weitere Empfänger einfach nacheinander
   koppeln, solange das Fenster offen ist.

Kurzer Druck am Empfänger bricht die Suche ab. Findet er 60 s lang keine
Station, zeigt er „KEINE STATION“ und bleibt bei seiner bisherigen Station.

Die Kameranummer kommt weiter vom Drehschalter; Pairing ändert nur, zu
welcher Station ein Empfänger gehört.

**Sicherheit:** Während das Fenster offen ist, sendet die Station ihren
Schlüssel unverschlüsselt. Wer in diesen 60 s mithört, könnte ihn lesen. Für
den Eigenbedarf ist das in Ordnung; das Fenster schließt nach 60 s oder per
Knopf.

## Bedienung am Gerät

| Eingabe | Wirkung |
| --- | --- |
| Pair-Knopf | Pairing starten, nochmal drücken beendet |
| Rad drehen (Startseite) | Kameraliste |
| Rad drücken | Menü öffnen, Eintrag wählen, Wert übernehmen |
| Rad 0,8 s gedrückt halten | eine Ebene zurück |
| 30 s keine Eingabe | zurück zur Startseite |

**Startseite:** oben Quelle mit Status und Funkkanal („ATEM ok K6“), in der
Mitte die Kameras 1 bis 16 (gefüllt = Program, doppelter Rahmen = Preview,
Rahmen = Empfänger online), unten die wichtigste Meldung: Pairing-Zeit, Pack
gezogen, Kamera offline, doppelte Nummer, Akku unter 20 %, Mischer getrennt,
sonst Stationsname und IP.

**Menü:**

- **Pairing starten** (läuft es, Restzeit und Liste der gekoppelten Empfänger)
- **Kameras:** Liste mit Nummer, Tally, Akku und Signal; pro Kamera
  *Identifizieren* (blinkt 5 s weiß) und *Entkoppeln* (mit Rückfrage)
- **Quelle:** ATEM, OBS, vMix oder keine; danach die IP-Adresse des Mischers
  Gruppe für Gruppe mit dem Rad einstellen (Klick = nächste Gruppe, Halten =
  vorige). Port ist der Standard der Quelle. Nur ein OBS-Passwort geht nicht
  am Gerät.
- **Helligkeit alle:** vordere LED aller Empfänger in 10-%-Schritten
- **Funkkanal:** 1 bis 13
- **Info:** Name, IP, Netz-ID, Kanal, Quelle, Firmware

**Status-LED** (vorne):

| Farbe | Bedeutung |
| --- | --- |
| grün | mit dem Mischer verbunden, alles in Ordnung |
| rot blinkend | Mischer eingestellt, aber nicht verbunden |
| gelb blinkend | ein Empfänger braucht Aufmerksamkeit (Pack, offline, Akku) |
| blau blinkend | Pairing offen |
| rot | Funk ausgefallen |
| weiß gedimmt | keine Quelle eingestellt |

## Verdrahtung

Alles geht an die **UEXT-Buchse** (10-polig, 2,54 mm) und den Taster BUT1 der
Olimex-Platine; am Board muss nichts gelötet werden. Ein 10-poliges
Flachbandkabel mit Pfostenstecker führt zur Frontplatine.

| UEXT-Pin | GPIO | an |
| --- | --- | --- |
| 1 | | 3,3 V: OLED VCC |
| 2 | | GND: OLED, Encoder C, Encoder-Taster, Pair-Knopf, LED |
| 5 | 16 | OLED SCL |
| 6 | 13 | OLED SDA |
| 9 | 14 | Encoder A (interner Pull-up) |
| 3 | 4 | Encoder B (interner Pull-up) |
| 10 | 5 | Encoder-Taster (interner Pull-up) |
| 7 | 15 | Status-LED WS2812B, Daten über 330 Ω |
| – | 34 | Pair-Knopf: parallel zu BUT1 auf der Platine (Pull-up ist auf dem Board) |

Die WS2812B braucht 5 V: vom 5-V-Pin der Erweiterungsleiste der Olimex (bei
PoE und USB vorhanden). 100 nF direkt an die LED. Pinbelegung steht auch in
`src/bridge/pins.h`.

Kein OLED angeschlossen? Die Station läuft trotzdem; in der Konsole steht
dann `panel: no OLED found`.

## Teile (kompakt)

| Teil | Vorschlag | Hinweis |
| --- | --- | --- |
| OLED | 1,3″ SH1106 128×64, I2C (4 Pins) | Modul ca. 35 × 33 mm. Ein 0,96″ SSD1306 wie im Empfänger geht auch, dann in `station_panel.cpp` die Zeile mit `SH1106` gegen `SSD1306` tauschen |
| Dreh-Drück-Rad | Bourns PEC09 mit Taster (9 mm Gehäuse, z. B. PEC09-2320F-S0015) | deutlich kleiner als die üblichen 12-mm-EC11. Rastung beachten, siehe unten |
| Knopf für das Rad | Ø 12–15 mm, flach, Rändel | für 6-mm-D-Welle |
| Pair-Knopf | 6 × 6 mm Printtaster auf der Frontplatine mit Ø 4 mm Stößel durch die Front, leicht versenkt | klein und gegen versehentliches Drücken geschützt |
| Status-LED | 1 × WS2812B-2020 oder -5050 hinter Ø 3 mm Lichtleiter | |
| Antenne | U.FL-auf-SMA-Pigtail (Schottdurchführung) + 2,4-GHz-Stabantenne 3–5 dBi | ersetzt die beiliegende Klebeantenne, deutlich mehr Reichweite |
| USB-C | USB-C-Einbaubuchse mit kurzem Kabel auf Micro-USB (Panel-Mount-Verlängerung) | speist die Station und erlaubt Firmware-Updates ohne Öffnen |

**Rastung des Rads:** Encoder mit gleich vielen Impulsen wie Raststufen (z. B.
15/15, 20/20) brauchen `kEncoderTransitionsPerDetent = 4` (Standard), solche
mit halb so vielen Impulsen (12 Impulse / 24 Rasten) `2`. Springt die
Auswahl pro Klick um zwei, auf 4 stellen; braucht es zwei Klicks, auf 2.

## Versorgung: PoE oder USB-C

- **PoE** (802.3af) über das Netzwerkkabel: der Normalfall.
- **USB-C:** 5 V über die Einbaubuchse an die Micro-USB-Buchse der Olimex.
  So läuft die Station auch an einem Switch ohne PoE (Netzteil oder Powerbank
  plus Netzwerkkabel).

Beim ISO-Modell sind PoE-Teil und Rest galvanisch getrennt, beides darf
gleichzeitig stecken (Olimex). Das am ersten Muster prüfen, siehe
[Prüfliste](hardware-checklist.md).
