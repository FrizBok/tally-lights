# Station: Bedienteil, Pairing und Aufbau

Die Station (Bridge, Olimex ESP32-POE-ISO-EA) lässt sich komplett am Gerät
bedienen: ein 1,9″-Farbdisplay, ein Dreh-Drück-Rad und ein
Ein/Aus-Taster, dessen Leuchtring die Status-LED ist.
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

## Mehr als 16 Kameras: zweite Station

Eine Station versorgt bis zu 16 Kameras. Für mehr kommt eine zweite (und
dritte) Station dazu, die **dieselbe Quelle mit derselben Mischer-Adresse**
eingestellt hat. Solche Stationen bilden einen Verbund:

- Sie finden sich im Regienetz selbst (mDNS, Dienst `_tally._tcp`).
- Jede bekommt eine **Bank**: 1 = Kameras 1–16, 2 = 17–32, 3 = 33–48.
  Automatisch nimmt eine neue Station die nächste freie Bank; im Menü
  *Bank* oder in der Weboberfläche lässt sich die Bank fest einstellen.
  Eine automatische Bank bleibt, auch wenn die andere Station mal weg ist,
  damit sich während einer Sendung keine Nummer ändert.
- Die Nummer am Empfänger bleibt bei 1 bis 16. Ein Empfänger an der
  zweiten Station mit Nummer 3 zeigt **19** an. Display und Startseite der
  Station zeigen ebenfalls 17–32.
- Eingänge folgen der Bank: Platz 3 der zweiten Station hört standardmäßig
  auf Eingang 19. Selbst geänderte Zuordnungen bleiben, wie sie sind.
- Liegen zwei Stationen auf demselben Funkkanal, wechselt die mit der höheren
  Bank auf einen freien von 1, 6, 11. Ihre Empfänger finden den neuen Kanal
  selbst.
- Die Weboberfläche jeder Station zeigt oben alle Stationen des Verbunds als
  Reiter und die Live-Tally aller Kameras untereinander.

Stationen mit einem **anderen Mischer** (andere Adresse oder andere Quelle)
gehören zu einer anderen Regie und bleiben getrennt: eigene Weboberfläche,
Bank 1, eigene Nummern ab 1. Nutzen zwei Stationen am selben Mischer
dieselbe Bank (beide fest eingestellt), meldet das Display „Bank 1 doppelt!“
und die Weboberfläche einen roten Hinweis.

Alle Stationen und Empfänger brauchen dafür Firmware 0.11 (Funkprotokoll
Version 3).

## Pairing

1. An der Station im Menü *Pairing starten* wählen (oder
   Weboberfläche → *Pairing starten*, Konsole `pair`). Die Station ist 60 s
   koppelbar, das Display zählt herunter, der Leuchtring blinkt schnell.
2. Am Empfänger den **Knopf 5 s halten**, bis das Display „PAIRING“ zeigt
   (vorher zeigt es nacheinander NUMMER und AUS), dann loslassen. Der Empfänger zeigt „PAIRING, Suche
   Station“, hinten blinkt die LED weiß.
3. Er hört alle Kanäle ab (gut 3 s), nimmt die Station mit dem stärksten
   Signal und fragt dort an. Die Station bestätigt, der Empfänger blinkt
   2 s weiß und zeigt „GEKOPPELT Regie“.
4. Die Station zeigt „Kam 3 gekoppelt“. Weitere Empfänger einfach nacheinander
   koppeln, solange das Fenster offen ist.

Kurzer Druck am Empfänger bricht die Suche ab. Findet er 60 s lang keine
Station, zeigt er „KEINE STATION“ und bleibt bei seiner bisherigen Station.

Die Kameranummer bleibt, wie sie ist (Taster oder Weboberfläche); Pairing ändert nur, zu
welcher Station ein Empfänger gehört.

**Sicherheit:** Während das Fenster offen ist, sendet die Station ihren
Schlüssel unverschlüsselt. Wer in diesen 60 s mithört, könnte ihn lesen. Für
den Eigenbedarf ist das in Ordnung; das Fenster schließt nach 60 s oder per
Knopf.

## Bedienung am Gerät

| Eingabe | Wirkung |
| --- | --- |
| BUT1 auf der Olimex (innen, nur Service) | Pairing starten, nochmal drücken beendet |
| Rad drehen (Startseite) | Kameraliste |
| Rad drücken | Menü öffnen, Eintrag wählen, Wert übernehmen |
| Rad 0,8 s gedrückt halten | eine Ebene zurück |
| Ein/Aus kurz | zurück zur Startseite |
| Ein/Aus 2 s halten | Standby (siehe unten) |
| im Standby: Ein/Aus, Rad oder Pair drücken | aufwachen, Startseite |
| 30 s keine Eingabe | zurück zur Startseite |

**Startseite:** oben ein Punkt für die Quelle (grün verbunden, rot getrennt,
grau keine), Quelle und Funkkanal („ATEM ok K6“), rechts beim Pairing ein
blaues Feld mit der Restzeit, im Verbund dahinter die Bank („B2“). In der
Mitte die Kameras 1 bis 16 (Bank 2: 17 bis 32) als Kacheln:
rot = Program, grün = Preview, grau = Empfänger online, dunkel = keiner da.
Unten die wichtigste Meldung (Warnungen blinken gelb): Pairing-Zeit, Pack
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
- **Bank:** Automatisch, 1–16, 17–32 oder 33–48 (siehe „Mehr als 16 Kameras“)
- **Info:** Name, IP, Netz-ID, Kanal, Bank, Quelle, Firmware

**Leuchtring am Ein/Aus-Taster** (Status-LED, einfarbig grün; was genau
los ist, steht auf dem Display):

| Ring | Bedeutung |
| --- | --- |
| leuchtet | läuft, mit dem Mischer verbunden |
| leuchtet halb | läuft, keine Quelle eingestellt |
| blinkt langsam (1 Hz) | bitte aufs Display schauen: Mischer nicht verbunden oder ein Empfänger braucht Aufmerksamkeit (Pack, offline, Akku) |
| blinkt schnell (2 Hz) | Pairing offen |
| flackert (4 Hz) | Funk ausgefallen |
| glimmt schwach | Standby |

**Standby:** Die Station kann sich nicht selbst stromlos schalten (PoE hält
sie am Leben). Ein/Aus 2 s halten schaltet daher in den Standby: Display
dunkel, keine Tally-Pakete (die Empfänger zeigen nach kurzer Zeit „kein
Signal“), Pairing zu. Netzwerk, Weboberfläche und Konsole laufen weiter; der
Mischer bleibt verbunden, damit nach dem Aufwachen sofort wieder Tally da
ist. Konsole: `standby on` / `standby off`. Pairing aus Weboberfläche oder
Konsole weckt die Station ebenfalls. Ganz aus: Netzwerkkabel bzw. USB-C
ziehen.

## Verdrahtung

Schritt für Schritt mit Lochraster-Layout, Kabelfarben und Einbaureihenfolge:
[station-bau.md](station-bau.md).

Die Frontplatine hängt an der **UEXT-Buchse** (10-polig, 2,54 mm) über ein
Flachbandkabel, dazu ein einzelner Draht von der Leiste EXT2 für die
Hintergrundbeleuchtung. Einen eigenen Pair-Taster gibt es nicht, Pairing
startet im Menü. Am Board muss
nichts gelötet werden (Pfostenstecker).

| Pin | GPIO | an |
| --- | --- | --- |
| UEXT 1 | | 3,3 V: Display VCC |
| UEXT 2 | | GND: Display GND und CS, Encoder C, alle Taster |
| UEXT 9 | 14 | Display SCL (SPI-Takt) |
| UEXT 8 | 2 | Display SDA (SPI-Daten). Ist auch DAT0 des SD-Slots, der bleibt frei |
| UEXT 7 | 15 | Display DC |
| UEXT 6 | 13 | Encoder A (interner Pull-up) |
| UEXT 5 | 16 | Encoder B (interner Pull-up) |
| UEXT 4 | 36 | Encoder-Taster (nur Eingang, 10-kΩ-Pull-up R37 auf dem Board) |
| UEXT 10 | 5 | Ein/Aus-Taster (10-kΩ-Pull-up R36 auf dem Board) |
| UEXT 3 | 4 | LED-Ring des Ein/Aus-Tasters (PWM) über Transistor, siehe unten |
| EXT2 5 | 33 | Display BLK (Hintergrundbeleuchtung, PWM) |
| – | 34 | BUT1 auf der Olimex: startet ebenfalls Pairing (Service, im Gehäuse) |

Display-RST über 10 kΩ an 3,3 V und 100 nF an GND (Reset beim Einschalten).
**LED-Ring:** Der Taster hat für die LED eigene Anschlüsse; sie leuchtet
nur, wenn die Firmware sie einschaltet. Eine „3-V“-LED hat meist keinen
Vorwiderstand eingebaut, darum: NPN-Transistor BC547 (oder BC337), Basis über
1 kΩ an GPIO 4, Emitter an GND; LED-Anode über 100 Ω an 5 V (5-V-Pin der
Erweiterungsleiste, bei PoE und USB vorhanden), Kathode an den Kollektor.
Das gibt rund 15–20 mA. Zu hell neben den Monitoren: `kRingBrightness` in
`src/bridge/pins.h` senken. Pinbelegung, SPI-Modus und Drehung des
Bilds stehen in `src/bridge/pins.h`. Bleibt das Bild schwarz, dort
`kTftSpiMode` von 3 auf 0 stellen; steht es auf dem Kopf, `kTftRotation` auf 3.

Ohne angeschlossenes Display läuft die Station normal weiter.

## Teile (kompakt)

| Teil | Vorschlag | Hinweis |
| --- | --- | --- |
| Farbdisplay | 1,9″ IPS ST7789, 170 × 320, SPI, 8 Pins (GND, VCC, SCL, SDA, RES, DC, CS, BLK) | aktive Fläche ca. 22 × 43 mm, Modul ca. 50 × 28 mm. Varianten ohne CS-Pin gehen auch |
| Dreh-Drück-Rad | Bourns PEC09 mit Taster (9 mm Gehäuse, z. B. PEC09-2320F-S0015) | deutlich kleiner als die üblichen 12-mm-EC11. Rastung beachten, siehe unten |
| Knopf für das Rad | Ø 12–15 mm, flach, Rändel | für 6-mm-D-Welle |
| Ein/Aus mit Leuchtring | 12-mm-Metalltaster mit LED-Ring, **tastend** (momentary, nicht rastend), LED grün 3 V, Sechskantmutter M12 | Einbauloch Ø 12 mm, Frontstärke bis ca. 5 mm, ca. 25 mm Einbautiefe; dazu BC547, 1 kΩ, 100 Ω |
| Antenne | U.FL-auf-SMA-Pigtail (Schottdurchführung) + 2,4-GHz-Stabantenne 3–5 dBi | ersetzt die beiliegende Klebeantenne, deutlich mehr Reichweite |
| USB-C | USB-C-Einbaubuchse hinten neben dem RJ45, Winkelkabel (ca. 150 mm) innen zur Micro-USB der Olimex | speist die Station und erlaubt Firmware-Updates ohne Öffnen |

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
