# Bauanleitung Empfänger Variante B (AA-Pack) und Pack

Variante B hat keinen Akku. Sie bekommt 5 V über USB-C aus einem selbst
gebauten 2 × AA-Pack. Zwei Superkondensatoren halten das Tally beim
Packwechsel etwa 35 s am Leuchten. Schaltung und Verhalten:
[receiver-usb.md](receiver-usb.md). Lichtleiste, Display, Taster,
Kabelfarben und Einbau sind wie bei Variante A
([bauanleitung-empfaenger.md](bauanleitung-empfaenger.md)); hier stehen
nur die Unterschiede.

Alle Maße sind aus Datenblättern geschätzt. Vor dem Bohren, Schneiden und
Drucken die echten Teile nachmessen.

## Aufbau im Gehäuse (72 × 36 × 34 mm)

Von vorne nach hinten:

1. **Lichtkammer:** Diffusor und Lichtleiste oben, wie bei A.
2. **Superkondensatoren:** 2 × 10 F (Ø 10 × 30 mm) liegend nebeneinander
   unten, unter der Lichtkammer. Daneben das 1/4″-Einschmelzgewinde.
3. **Hauptplatine** (Lochraster 70 × 23 mm) senkrecht in den
   Führungsnuten. Vorne XIAO und Pufferschaltung, hinten der Taster und die
   Drahtbrücken. Der 3,3-V-Regler liegt flach im Boden vor der Platine.
4. **Rückwand:** OLED, Rück-LED und der versenkte Tasterknopf.
5. **Rechte Seite:** USB-C-Buchse für das Pack, in eine gedruckte Tasche
   an der Seitenwand geklebt.

## Material

| Teil | Menge | Hinweis |
| --- | --- | --- |
| Lochraster 2,54 mm, 1,6 mm, doppelseitig | 70 × 23 mm | 1 Platte 3 × 7 cm je Empfänger (z. B. QUARKZMAN 70 × 30 mm, 24 × 10 Löcher): eine Reihe abtrennen, bleiben 24 × 9. gleiche Platte wie bei A. Übersicht: [Lochrasterplatten kaufen](bauanleitung-empfaenger.md#lochrasterplatten-kaufen) |
| Seeed XIAO ESP32-S3 mit FPC-Antenne | 1 | Stiftleisten 2 × 7 |
| Superkondensator 10 F / 3,0 V, Ø 10 × 30 | 2 | in Reihe, je 2,4 V |
| LTC3225 (DFN-10, 3 × 3 mm) | 1 | Kondensator-Lader, auf Adapter DFN-10 → 2 × 5 Pins, 7,62 mm |
| LM66100 (SC-70-6) | 2 | ideale Dioden, auf Adapter SC-70-6 → 2 × 3 Pins, 7,62 mm |
| Pololu S8V9F3 (3,3 V Buck-Boost) | 1 | 10 × 16,5 mm, läuft bis 1,4 V hinunter |
| USB-C-Buchse, Breakout nur Strom | 1 | mit 5,1 kΩ an CC1 und CC2 (Verbraucherseite) |
| Kondensator 1 µF Keramik (X5R/X7R) | 1 | Pumpkondensator LTC3225 |
| Kondensator 2,2 µF Keramik | 1 | Eingang LTC3225 |
| Widerstand 24 kΩ | 1 | R7, Ladestrom 75 mA |
| Widerstand 330 Ω | 2 | R1, R2 (Datenleitungen) |
| Widerstand 100 kΩ | 4 | R3, R4 (Kondensatorspannung), R5, R6 (USB-Spannung) |
| Elko 470 µF / 6,3 V, Ø 8 × 7 mm (flach) | 1 | an der 5-V-Schiene |
| Kondensator 100 nF | 1 | neben dem Elko |
| Stiftleiste 2-polig + Jumper | 1 | J1 |
| OLED, Lichtleiste, Rück-LED, Taster 6 × 6 mit gedrucktem Knopf | je 1 | wie bei A |

Den Ladestrom setzt R7: 24 kΩ ergeben etwa 75 mA in die Kondensatoren und
150 mA aus dem Pack. Mehr schafft der Step-up im Pack bei fast leeren
Zellen nicht zusätzlich zum Betrieb. Nach einem normalen Packwechsel ist
der Puffer in etwa einer Minute wieder voll, von ganz leer in etwa fünf.

### Löten der SMD-Teile

LTC3225 und LM66100 gibt es nur als winzige SMD-Bauteile. Sie kommen auf
kleine Adapterplatinen mit Stiftleisten, die dann wie ein normales Bauteil
ins Lochraster gesteckt werden.

- **LM66100:** mit feiner Spitze, viel Flussmittel und Entlötlitze gut von
  Hand machbar.
- **LTC3225:** hat unten eine Massefläche, die verlötet sein muss. Am
  sichersten mit Heißluft oder einer Heizplatte und Lötpaste. Danach mit
  der Lupe auf Brücken prüfen.
- Die Pinnummern auf dem Adapter mit dem Datenblatt abgleichen. Die
  Zeichnung unten nimmt an: Pin 1 unten links, Zählung gegen den
  Uhrzeigersinn.

## Platine

Vorderseite zeigt nach vorne zu den Kondensatoren, Rückseite zum Display.
Spalten 1–24 von links nach rechts, von vorne gesehen; Reihen 1–9 von
oben nach unten.

![Lochraster Variante B Vorderseite](img/lochraster-b-vorne.svg)

![Lochraster Variante B Rückseite](img/lochraster-b-hinten.svg)

| Teil | Seite | Lage (Spalte, Reihe) |
| --- | --- | --- |
| XIAO, USB-C nach links | vorne | Pins Spalte 1–7, Reihe 2 (D0…D6) und Reihe 8 (5V, GND, 3V3, D10, D9, D8, D7) |
| Lötpunkte Lichtleiste 5V / DIN / GND | vorne | Spalte 8, 9, 10, Reihe 1 |
| R1, R2 330 Ω, stehend | vorne | Spalte 8 und 9, Reihe 2–5 |
| R3, R4 100 kΩ, stehend | vorne | Spalte 10 und 11, Reihe 2–5 |
| 100 nF | vorne | Spalte 12, Reihe 2–5 |
| Elko 470 µF, stehend | vorne | Spalte 9–11, Reihe 6–8 |
| Lötpunkte Kondensatoren SC+ / CX / GND | vorne | Spalte 8, 9, 10, Reihe 9 |
| LTC3225 auf Adapter | vorne | Spalte 13–17, Reihe 2 (COUT, VIN, GND, PROG, VSEL) und Reihe 5 (C+, C−, CX, SHDN, PGOOD) |
| 2,2 µF zwischen VIN und GND | vorne | Spalte 14–15, Reihe 1 |
| R7 24 kΩ von PROG nach GND | vorne | Spalte 16–17, Reihe 1 |
| 1 µF zwischen C+ und C− | vorne | Spalte 13–14, Reihe 6 |
| Lötpunkte Regler VIN / GND / OUT | vorne | Spalte 13, 14, 15, Reihe 9 |
| J1 (3,3 V vom Regler zum XIAO) | vorne | Spalte 16–17, Reihe 9 |
| LM66100 „USB“ auf Adapter | vorne | Spalte 19–21, Reihe 2 und 5 |
| LM66100 „Puffer“ auf Adapter | vorne | Spalte 18–20, Reihe 6 und 9 |
| R5, R6 100 kΩ, stehend | vorne | Spalte 22 und 23, Reihe 1–4 |
| Lötpunkte USB-C VBUS / GND | vorne | Spalte 24, Reihe 1 und 2 |
| Taster 6 × 6 | hinten | Beinchen Spalte 22 und 24, Reihe 5 und 8 (Mitte Spalte 23, Reihe 6,5) |
| Lötpunkte Rück-LED 5V / DIN / GND | hinten | Spalte 18, 19, 20, Reihe 1 |

### Verbindungen auf der Platine (Drahtbrücken, Rückseite)

Zwei Leitungen tragen den Strom: **VBUS** (5 V vom Pack, nur solange es
steckt) und die **Schiene** (5 V mit Pack, im Puffer 4,8 V abwärts).

| Von | Nach |
| --- | --- |
| VBUS (Lötpunkt Spalte 24) | LTC3225 VIN und SHDN, LM66100 „USB“ VIN, R5 |
| LTC3225 COUT | Lötpunkt SC+, LM66100 „Puffer“ VIN, R3 |
| LTC3225 CX | Lötpunkt CX |
| LTC3225 VSEL | GND (4,8 V Ladeschluss, 2,4 V je Kondensator) |
| LTC3225 PGOOD | frei |
| LM66100 beide: VOUT | Schiene |
| LM66100 beide: CE | an den eigenen VOUT (sperrt Rückstrom) |
| LM66100 beide: ST | GND |
| Schiene | Elko +, 100 nF, 5V Lichtleiste, 5V Rück-LED, Regler VIN |
| Regler OUT | J1, von J1 weiter an XIAO 3V3 |
| XIAO 5V | **nicht anschließen** |
| GND-Bahn entlang Reihe 9 | XIAO GND, LTC3225 GND, beide LM66100 GND, Elko −, 100 nF, R4, R6, R7, Lötpunkt GND Kondensatoren, Regler GND, USB-C GND, Taster Spalte 24, GND Lichtleiste und Rück-LED |
| R3 → D0 → R4 → GND | Kondensatorspannung |
| R5 → D8 → R6 → GND | USB-Spannung (Pack steckt?) |
| D1 → R1 | DIN Lichtleiste |
| D2 → R2 | DIN Rück-LED |
| D3 | Taster Spalte 22 |
| D4 / D5 | OLED SDA / SCL |

Der Regler-Pin EN bleibt frei, der Regler ist dann eingeschaltet.

### Kabel zu den Teilen

| Von | Nach | Farbe | Länge |
| --- | --- | --- | --- |
| Lötpunkte SC+ / CX / GND | oberer Kondensator +, Verbindung beider Kondensatoren, unterer Kondensator − | rot / grau / schwarz | 40 mm |
| Lötpunkte Regler VIN / GND / OUT | S8V9F3 VIN / GND / VOUT | rot / schwarz / gelb | 40 mm |
| Lötpunkte USB-C | USB-C-Breakout VBUS / GND | rot / schwarz | 30 mm |
| Lichtleiste, Rück-LED, OLED, Antenne | wie bei A | wie bei A | wie bei A |

Bei den Superkondensatoren markiert der Streifen den Minuspol. Die beiden
Kondensatoren in Reihe: Minus des oberen an Plus des unteren, dort der
graue Draht zu CX.

## Reihenfolge beim Löten

1. Gehäuse als Probe drucken, Lochraster zuschneiden, in den Nuten testen.
2. LTC3225 und die beiden LM66100 auf die Adapter löten, Stiftleisten
   dran, unter der Lupe prüfen.
3. Firmware einmal auf den losen XIAO flashen (`power pack` setzen, siehe
   unten).
4. XIAO, Widerstände, Kondensatoren, Elko, J1 einlöten.
5. Adapter einstecken und löten.
6. Taster von hinten einsetzen, vorne löten.
7. Drahtbrücken nach der Tabelle, jede Verbindung mit dem
   Durchgangsprüfer messen. Schiene, VBUS und 3,3 V gegen GND dürfen keinen
   Durchgang haben.
8. Kabel zu Kondensatoren, Regler, USB-C-Buchse, Lichtleiste, Rück-LED
   und OLED.

## Erster Test

1. **Ohne Kondensatoren.** Pack oder USB-Netzteil an die USB-C-Buchse:
   Schiene 4,9–5,0 V, Regler OUT 3,3 V, XIAO startet.
2. Konsole (115200): `power pack` (wird sofort gespeichert). `info` zeigt USB-Spannung um
   5 V.
3. Ausstecken, **Kondensatoren anlöten** (Polarität!), wieder einstecken.
   An SC+ steigt die Spannung in etwa fünf Minuten auf 4,8 V, an CX auf
   etwa 2,4 V. Kein Kondensator darf über 2,7 V kommen.
4. Pack ziehen: Display zeigt „PUFFER“, die Lichtleiste bleibt an.
   Wieder einstecken: „Pack 0:00“.

Zum Flashen über das XIAO-USB den Jumper J1 ziehen, sonst arbeiten zwei
3,3-V-Quellen gegeneinander.

## Einbau

1. Gewindeeinsätze einschmelzen (1/4″ unten, 4 × M2,5 für den Deckel),
   dann die beiden ARRI-Stiftlöcher mit Ø 3,0 nachbohren wie bei A (B hat
   noch keine Druckdatei; die Löcher Ø 3 auf Lochkreis Ø 10,4 links und
   rechts vom Gewinde mit einplanen).
2. Kondensatoren unten vorne einkleben, Regler flach auf den Boden vor der
   Platine (Schaumklebeband).
3. USB-C-Breakout in die Tasche rechts kleben, Buchse bündig zur Wand.
   Wie bei A gehört neben die Eingangsbuchse ein Blitz und neben die
   XIAO-Buchse „</>“ (B hat noch keine eigene Druckdatei; die Symbole beim
   Zeichnen mit übernehmen).
4. Diffusor, Lichtleiste, OLED und Rück-LED wie bei A.
5. Tasterknopf von innen in die Rückwand stecken, Platine in die Nuten
   schieben, Antenne unter den Deckel, Deckel zu.

**Ein/Aus bei B:** B selbst hat keinen Schalter; ein- und ausgeschaltet
wird mit dem Schiebeschalter am Pack.

## Das AA-Pack (66 × 36 × 24 mm)

![Verdrahtung AA-Pack](img/aa-pack-verdrahtung.svg)

| Teil | Menge | Hinweis |
| --- | --- | --- |
| 2 × AA, Federkontakte oder Halter | 1 Satz | Zellen nebeneinander, in Reihe |
| Pololu U1V11F5 (5-V-Step-up) | 1 | startet ab 0,5 V, etwa 0,4–0,5 A bei 2,4 V |
| USB-C-Buchse, Breakout nur Strom | 1 | **ohne** 5,1 kΩ an CC, dafür 2 × 56 kΩ von CC1 und CC2 nach VBUS |
| Schiebeschalter | 1 | im Deckel |
| LED grün + 1 kΩ | 1 | „Pack an“, optional |
| Clip, Klettband, 1/4″-Einsatz | | Halterung am Rig |
| Winkelkabel USB-C auf USB-C, ca. 30 cm | 1 | |

Die meisten USB-C-Breakouts haben 5,1 kΩ an CC eingebaut. Das ist die
Beschaltung eines Verbrauchers. Für das Pack diese beiden Widerstände
auslöten und je 56 kΩ nach VBUS setzen. Steckt jemand dann ein Handy an,
versucht es nicht, das Pack zu „laden“.

**Aufbau:** Zellen liegen nebeneinander zwischen Federkontakten, + und −
gegenläufig, an einem Ende mit einer Brücke verbunden. Am anderen Ende
sitzen Step-up und USB-C-Buchse, die Buchse zeigt zur Seite. Schalter im
Deckel zwischen Zellen-Plus und VIN.

**Test:** Zellen einlegen, Schalter an, an der Buchse 5 V messen. Dann das
Pack an den Empfänger: Display zeigt „Pack 0:00“. `packtime` an den
Zelltyp anpassen (siehe [receiver-usb.md](receiver-usb.md)).
