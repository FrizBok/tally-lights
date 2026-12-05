# Bauanleitung Empfänger (Lochraster)

Diese Anleitung baut **Variante A**: LiPo-Flachakku, Lichtleiste vorne,
Display hinten, alles auf einer Lochrasterplatine, die
senkrecht in Führungsnuten im Gehäuse steckt. Die Unterschiede für
Variante B (AA-Pack) stehen am Ende. Maße und Skizzen des Gehäuses:
[Gehäuseentwurf](https://claude.ai/artifact/9MfLMRgp1LgNV6rhunUhZj).
Druckdateien, Druckhinweise und Einsätze:
[hardware/gehaeuse](../hardware/gehaeuse/README.md).

Alle Maße sind aus Datenblättern geschätzt. Vor dem Bohren, Schneiden und
Drucken die echten Teile nachmessen.

## Aufbau im Gehäuse (76 × 42 × 41 mm)

Von vorne nach hinten:

1. **Lichtkammer:** Diffusor, 6 mm dahinter die Lichtleiste auf einem
   gedruckten Halter. Darunter im Boden das 1/4″-Einschmelzgewinde mit
   zwei ARRI-Passstiftlöchern links und rechts (Verdrehsicherung).
2. **Akku** 68 × 36 × 11 mm, hochkant in einem gedruckten Schacht.
3. **Hauptplatine** (ganze Lochrasterplatte 3 × 7 cm) senkrecht in zwei
   Führungsnuten. Die Nuten sitzen in Innenleisten an den Seitenwänden,
   weil die Platte 70 mm breit ist und das Gehäuse für den Akku breiter. Vorne
   XIAO, Ladeplatine und Boost, hinten der Taster und die Drahtbrücken.
4. **Hinter der Platine rechts:** der Ein/Aus-Schiebeschalter in einer
   gedruckten Halterung, der Schiebeknopf schaut durch einen Schlitz in der
   rechten Seitenwand.
5. **Rückwand:** OLED, Rück-LED und der Tasterknopf, versenkt in einer
   Öffnung Ø 6,6 mm.

Unter dem Deckel: nur die Antenne (hinten links).

## Material

| Teil | Menge | Hinweis |
| --- | --- | --- |
| Lochraster 2,54 mm, 1,6 mm dick, doppelseitig | 70 × 30 mm | eine ganze 3 × 7 cm Platte (z. B. QUARKZMAN, 24 × 10 Löcher), kein Zuschnitt |
| Seeed XIAO ESP32-S3 mit FPC-Antenne | 1 | |
| Stiftleiste 2,54 mm | 2 × 7 | für den XIAO |
| Ladeplatine USB-C TP4056 mit Schutz, 28 × 17 mm (ARCELI) | 1 | lädt mit 1 A, gibt nur die Akkuspannung aus (3,0–4,2 V) |
| Mini-Boostmodul 5/8/9/12 V (GTIWUNG), 22 × 11 mm, 1,2 g | 1 | macht die 5 V für XIAO und LEDs; Lötpads A und B **offen lassen** (= 5 V) |
| LiPo 3,7 V 3000 mAh, 68 × 36 × 11, JST | 1 | mit Schutzschaltung |
| JST-Buchse passend zum Akkustecker | 1 | Polarität prüfen, siehe unten |
| OLED 0,96″ SSD1306 I2C | 1 | |
| LED-Streifen WS2812B, 144 LEDs/m | 8 LEDs | Lichtleiste vorne |
| WS2812B einzeln oder 1 LED vom Streifen | 1 | Rück-LED |
| Taster 6 × 6 mm, THT, 4 Beinchen | 1 | auf der Platinen-Rückseite, gedruckter Knopf durch die Rückwand |
| Schiebeschalter 1P2T, 12,7 × 6,6 × 13,2 mm, Knopf 5 mm (vorhanden) | 1 | Ein/Aus, in der Halterung rechts hinter der Platine, mit Litzen angeschlossen |
| Widerstand 330 Ω | 2 | R1, R2 (Datenleitungen) |
| Widerstand 100 kΩ | 2 | R3, R4 (Akkumessung) |
| Elko 470 µF / 10 V, Ø 6,3 × 12 mm (höchstens Ø 6,3) | 1 | an 5 V der LEDs, liegt flach zwischen Platine und Akku |
| Kondensator 100 nF | 1 | neben dem Elko |
| Silikonlitze AWG 26–28 | Farben siehe unten | |
| Gewindeeinsatz 1/4″-20, kurz (6,4 mm) | 1 | Boden |
| Bohrer Ø 3,0 mm (HSS) | 1 | zum Aufbohren der ARRI-Stiftlöcher, einmal für alle Gehäuse |
| Einschmelzmuttern M2 kurz (Ø 3,6 × 3) + Schrauben M2 × 6 Senkkopf | 4 | Deckel |
| Schaumklebeband 1 mm, doppelseitig (Montageband, z. B. 3M VHB), Schrumpfschlauch, Heißkleber | | hält Ladeplatine und Boost |

## Lochrasterplatten kaufen

Alle Platinen sind Lochraster 2,54 mm, 1,6 mm dick, doppelseitig mit
durchkontaktierten Lötaugen (die üblichen grünen oder blauen FR4-Platten).

| Platine | Zuschnitt | Löcher | aus Platte | Stück je Platte |
| --- | --- | --- | --- | --- |
| Empfänger A | 70 × 30 mm, ganze Platte | 24 × 10 | 3 × 7 cm (z. B. QUARKZMAN 70 × 30) | 1 |
| Empfänger B | 70 × 23 mm | 24 × 9 | 3 × 7 cm (z. B. QUARKZMAN 70 × 30, 24 × 10) | 1 (eine Reihe abtrennen) |
| Station, Bedienplatine | 61 × 30,5 mm | 24 × 12 | 5 × 7 cm oder größer | 1 (die 3 × 7 cm Platte hat nur 10 Reihen) |

**Für 8 Empfänger, egal ob A oder B:** 8 Platten 3 × 7 cm (eine
10er-Packung, zwei bleiben für Fehler). **Für die Station:**
eine Platte 5 × 7 cm oder größer.

Schneiden (nur B und Station): mit Cutter entlang einer Lochreihe mehrmals ritzen und über
eine Tischkante brechen, Kanten glatt feilen. Danach in den Nuten des
Probedrucks testen.

## Kabelfarben

| Farbe | Bedeutung |
| --- | --- |
| rot | 5 V |
| schwarz | GND |
| gelb | 3,3 V (nur OLED) |
| orange | Daten Lichtleiste |
| grün | Daten Rück-LED |
| blau | SDA |
| weiß | SCL |
| lila | Taster |

## Platine

Die Platine hat zwei Seiten: Die **Vorderseite** zeigt zum Akku und trägt
die Bauteile, die **Rückseite** zeigt zum Display, dort liegen die
Drahtbrücken. Spalten 1–24 zählen von links nach
rechts, von vorne gesehen; Reihen 1–10 von oben nach unten. Die Platte
hat links und rechts gut 5 mm Rand ohne Löcher; dort stecken XIAO-Buchse und
Ladeplatine ein Stück über.

![Lochraster Vorderseite](img/lochraster-a-vorne.svg)

![Lochraster Rückseite](img/lochraster-a-hinten.svg)

| Teil | Seite | Lage (Spalte, Reihe) |
| --- | --- | --- |
| XIAO, USB-C nach links über den Rand | vorne | Pins Spalte 1–7, Reihe 2 (D0…D6) und Reihe 8 (5V, GND, 3V3, D10, D9, D8, D7) |
| JST-Buchse Akku | vorne | Spalte 8–9, Reihe 1 |
| R3, R4 100 kΩ, stehend | vorne | Spalte 8 und 9, Reihe 3–6 |
| R1, R2 330 Ω, stehend | vorne | Spalte 10 und 11, Reihe 3–6 |
| Lötpunkte Lichtleiste 5V / DIN / GND | vorne | Spalte 10, 11, 12, Reihe 1 |
| Elko 470 µF, 6 × 12 mm, liegend | vorne | Körper über Spalte 12–14, Reihe 2–6; Beinchen nach unten umgebogen in Spalte 12 (−, Streifen) und 13 (+), Reihe 7 |
| 100 nF | vorne | Spalte 12–13, Reihe 9, neben den Elko-Beinchen |
| Lötpunkt 5 V vom Boost | vorne | Spalte 15, Reihe 10 |
| Ladeplatine auf Schaumklebeband | vorne | Spalte 16–24 und rechter Rand, Reihe 1–5, steht 2 mm über die Oberkante (Platz bis zum Deckel), USB-C nach rechts bündig zum Rand, Lötpads (OUT+, B+, B−, OUT−) links |
| Boost auf Schaumklebeband | vorne | Spalte 18–24 und rechter Rand, Reihe 7–10 (bis an die Unterkante), Eingang (+/−) links, Ausgang (+/−) rechts |
| Taster 6 × 6 | hinten | Beinchen Spalte 15 und 17, Reihe 6 und 9 (Mitte Spalte 16, Reihe 7,5); Beinchen leicht aufbiegen, sie haben 6,5 × 4,5 mm Abstand |
| Lötpunkte Rück-LED 5V / DIN / GND | hinten | Spalte 19, 20, 21, Reihe 1 |
| frei lassen | hinten | Spalte 23–24, Reihe 5–9: Dort liegt der Schiebeschalter an der Platine an |
| Durchführung Schalter-Litzen | – | Reihe 6, Spalte 20 und 21 (freie Löcher) |

Den Reihenabstand des XIAO (hier 6 Raster)
am echten Teil nachmessen und die Lage notfalls um ein Raster verschieben.
Vorne ist bis zum Akku nur gut 6 mm Platz: alle Bauteile liegen flach.

Beim Taster sind je zwei Beinchen innen verbunden (die 6,5 mm auseinander).
Mit dem Durchgangsprüfer nachmessen: Spalte 15 und Spalte 17 dürfen nur bei
gedrücktem Taster Durchgang haben.

### Verbindungen auf der Platine (Drahtbrücken, Rückseite)

| Von | Nach |
| --- | --- |
| XIAO 5V | 5-V-Lötpunkt (vom Boost), Elko +, 100 nF, 5V Lichtleiste, 5V Rück-LED |
| XIAO GND | GND-Bahn entlang Reihe 10: Elko −, 100 nF, R4, GND Lichtleiste, GND Rück-LED, Taster Spalte 17, Akku − |
| Akku + (JST) | R3 → D0 → R4 → GND (Spannungsteiler) |
| D1 | R1 → DIN Lichtleiste |
| D2 | R2 → DIN Rück-LED |
| D3 | Taster Spalte 15 |

### Kabel zu den Teilen

| Von | Nach | Farbe | Länge |
| --- | --- | --- | --- |
| JST-Buchse + / − | Ladeplatine B+ / B− | rot / schwarz | 40 mm |
| Ladeplatine OUT+ | Schiebeschalter Mitte (durch Reihe 6, Spalte 20) | rot | 40 mm |
| Schiebeschalter außen (einer der beiden) | Boost Eingang + (durch Reihe 6, Spalte 21) | rot | 40 mm |
| Boost Ausgang + | 5-V-Lötpunkt Spalte 15, Reihe 10 | rot | 30 mm |
| Ladeplatine OUT−, Boost Eingang − und Ausgang − | GND-Bahn | schwarz | 30 mm |
| Lötpunkte Lichtleiste | Lichtleiste 5V / DIN / GND | rot / orange / schwarz | 70 mm |
| Lötpunkte Rück-LED | Rück-LED 5V / DIN / GND | rot / grün / schwarz | 40 mm |
| XIAO 3V3 / GND / D4 / D5 (Rückseite) | OLED VCC / GND / SDA / SCL | gelb / schwarz / blau / weiß | 50 mm |
| XIAO u.FL | Antenne | Antennenkabel | 65 mm |

Der Schiebeschalter trennt den Akkustrom von der Ladeplatine zum Boost.
Aus heißt also wirklich aus: Boost, XIAO und LEDs sind stromlos. Der Akku
bleibt an der Ladeplatine, er lädt also auch, wenn der Schalter auf Aus
steht. Der Schalter ist für 2 A angegeben; der Empfänger zieht aus dem Akku
höchstens etwa 0,6 A. Die Ladeplatine gibt nur die
Akkuspannung aus; erst der Boost macht daraus 5 V. Ihre Lade-LEDs zeigen zur Platine und sind von außen nicht zu
sehen; den Ladestand zeigt das Display über die Akkuspannung.
Der Spannungsteiler hängt direkt am Akku und zieht dauerhaft etwa 20 µA;
das ist vernachlässigbar.

## Kabelführung im Gehäuse

- **Lichtleiste:** drei Litzen vom rechten Ende der Leiste über die
  Oberkante des Akkus (2 mm Luft unter dem Deckel, rechts von der Antenne)
  zu den Lötpunkten oben auf der Platine.
- **Akku:** das Kabel kommt oben links aus dem Akku, läuft über die
  Oberkante nach hinten zur JST-Buchse.
- **Schiebeschalter:** die zwei roten Litzen von Ladeplatine (OUT+) und
  Boost (Eingang +) vorne durch die freien Löcher Reihe 6, Spalte 20 und 21
  auf die Rückseite und von dort an die geraden Lötfahnen des Schalters.
  Die Litzen so lang lassen (40 mm), dass sich die Platine mit Schalter
  daneben aus den Nuten ziehen lässt.
- **OLED und Rück-LED:** auf der Rückseite, kurze Wege. Die OLED-Pins
  zeigen nach unten.
- **Antenne:** unter dem Deckel; das Kabel so lang lassen, dass der Deckel
  neben dem Gehäuse liegen kann.
- Nichts darf auf die Flächen des Akkus drücken. Litzen mit einem Tropfen
  Heißkleber an Wänden oder Halter fixieren, nie am Akku.

## Reihenfolge beim Löten

1. Gehäuse als Probe drucken ([Druckdateien](../hardware/gehaeuse/README.md)). Die ganze 3 × 7 cm Platte in die Nuten der
   Innenleisten schieben: sie soll leicht gleiten (Nut 1,7 mm breit,
   1,7 mm tief). Notfalls die Kanten etwas anschleifen.
2. Firmware einmal auf den XIAO flashen, solange er noch lose ist
   (`pio run -e receiver -t upload`).
3. Stiftleisten von der Rückseite durch die Platine stecken, den
   Kunststoffträger abziehen, den XIAO direkt aufsetzen und verlöten. So
   liegt er flach (etwa 5 mm über der Platine), was in die Lücke vor dem
   Akku passt. Die Pins auf der Rückseite kurz abknipsen.
4. Widerstände, Elko, 100 nF und JST-Buchse einlöten.
5. Taster von der Rückseite einsetzen und vorne löten. Er muss gerade
   sitzen, sonst trifft der Knopf die Öffnung nicht.
6. Drahtbrücken auf der Rückseite nach der Tabelle. Danach jede Verbindung
   mit dem Durchgangsprüfer messen, besonders 5 V gegen GND (darf keinen
   Durchgang haben).
7. Boost vorher einzeln prüfen: Eingang an Akku oder Labornetzteil 3,7 V,
   am Ausgang 5 V messen. A und B bleiben offen. Die kleine LED auf dem
   Boost leuchtet im Betrieb (etwa 1 mA); wer sie nicht will, lötet sie aus.
8. Ladeplatine und Boost mit Schaumklebeband aufkleben, Litzen anlöten.
   Vor dem Aufkleben die Pad-Reihenfolge an der Ladeplatine ablesen.
   Wie das hält, steht gleich unten.
9. Kabel an Lichtleiste, Rück-LED und OLED löten, jede Lötstelle mit
   Schrumpfschlauch.
10. Schiebeschalter: die beiden roten Litzen an die mittlere und eine
    äußere Lötfahne löten, Schrumpfschlauch über jede Fahne (die dritte
    bleibt frei, Schrumpfschlauch auch dort, damit nichts an GND kommt).
    Die Fahnen nicht umbiegen, sie zeigen später nach innen zur Platine.

### Wie Ladeplatine und Boost halten

Beide Module werden **nicht** eingelötet, sondern liegen flach auf
doppelseitigem Schaumklebeband (1 mm, möglichst ein festes Montageband wie
3M VHB, kein weiches Teppichband). Stiftleisten als Beine gehen hier nicht:
Vor der Platine ist bis zum Akkuschacht nur gut 6 mm Platz, und die
USB-C-Buchse der Ladeplatine liegt schon jetzt nur etwa 0,4 mm vor dem
Schacht. Mit 2,5 mm hohen Stiften stieße sie an, und die Buchse säße nicht
mehr in der Öffnung der Seitenwand.

So hält es trotzdem fest:

- **Klebeband vollflächig:** je ein Stück so groß wie das Modul, aber die
  Lötpads frei lassen. Platine vorher mit Isopropanol entfetten, das Modul
  eine halbe Minute fest andrücken. Das Band isoliert zugleich gegen die
  Lötaugen darunter: Auf der Vorderseite unter den Modulen keine Lötstellen
  setzen, die höher als 1 mm sind (Drahtbrücken liegen hinten).
- **Ladeplatine:** Beim Einstecken des USB-C-Kabels drückt die Kraft das
  Modul nach links. Darum zusätzlich eine Raupe Heißkleber an der linken
  Kante und hinter der Buchse zwischen Modul und Platine. Die Öffnung in
  der Seitenwand führt die Buchse, sobald alles eingebaut ist; seitlich
  und nach vorne kann sie nicht weg.
- **Boost:** wiegt fast nichts; Schaumklebeband reicht, dazu halten ihn die
  vier angelöteten Litzen.
- **Litzen:** vor dem Aufkleben anlöten, mit 1–2 mm Schrumpfschlauch an
  der Lötstelle, damit nichts auf ein Nachbarpad kippt.

## Erster Test (noch ohne Akku)

1. Akku noch nicht angeschlossen, XIAO-USB einstecken. (Auch später zum
   Flashen über die XIAO-Buchse den Schiebeschalter auf Aus stellen: Sonst
   arbeiten USB und Boost auf den 5 V gegeneinander.)
2. Serielle Konsole (115200), `info`: Firmware, Nummer.
3. Display zeigt die Nummer aufrecht; Taster kurz drücken ändert die
   Helligkeit. Taster halten: Das Display zeigt, was beim Loslassen
   passiert (Nummer, Pairing), mit Balken bis zum nächsten Schritt.
4. Mit laufender Station: Lichtleiste und Rück-LED zeigen Rot und Grün.

## Akku anschließen

1. **Polarität messen.** Bei JST-Steckern ist sie nicht einheitlich. Rot
   muss an B+ der Ladeplatine. Falsch herum kann das Modul oder den Akku
   zerstören.
2. Akku einstecken, USB-C an der Ladeplatine: Lade-LED (rot) leuchtet,
   bei vollem Akku blau oder grün. Vor dem Einbau sichtbar, danach nicht
   mehr. 3000 mAh sind mit 1 A in gut drei Stunden voll.
3. Schalter an, am Lötpunkt 5 V gegen GND messen: 4,9–5,1 V. Zeigt das
   Messgerät 8, 9 oder 12 V, ist an A oder B eine Brücke: sofort
   ausschalten, Brücke entfernen. Der XIAO verträgt höchstens 5,5 V.
4. Empfänger startet, `info` zeigt die Akkuspannung. Schalter aus: alles
   dunkel, der Akku lädt weiter.

## Einbau

Vorher: Neben den beiden USB-Buchsen sind Symbole 0,5 mm tief eingedruckt,
ein Blitz an der Ladebuchse (rechts) und „</>“ an der XIAO-Buchse (links,
Daten und Flashen). Mit einem weißen Lackstift ausmalen und die
überstehende Farbe sofort mit einem Tuch abziehen; in der Vertiefung
bleibt sie stehen.

1. **Zuerst alle Gewindeeinsätze einschmelzen** (1/4″ von unten, 4 × M2
   für den Deckel). Nie mit Akku im Gehäuse.
2. **ARRI-Stiftlöcher aufbohren:** Links und rechts vom 1/4″-Gewinde sitzen
   zwei Löcher Ø 3 mm auf einem Lochkreis Ø 10,4 mm (ARRI Pin-Lock für
   1/4″-20). Der Messingeinsatz ist dicker, als zwischen Gewinde und
   Stiften Platz ist, und ragt nach dem Einschmelzen etwa 0,7 mm in beide
   Löcher. Darum erst einschmelzen, dann jedes Loch mit einem Ø-3,0-Bohrer
   6 mm tief nachbohren (Klebeband am Bohrer als Tiefenmarke, langsam,
   möglichst im Bohrständer). Das gedruckte Loch führt den Bohrer, das
   Messing lässt sich leicht mitbohren. Späne ausblasen und prüfen: Ein
   Zubehör mit ARRI-Stiften muss sich bündig aufschrauben lassen.
3. Diffusor einkleben, Lichtleiste auf den Halter kleben, Halter einsetzen.
4. OLED mit den Eckbohrungen auf die Stifte an der Rückwand setzen, Rück-LED
   hinter ihr Fenster kleben.
5. Tasterknopf von innen in die Öffnung der Rückwand stecken (Kragen nach
   innen). Er fällt nicht heraus, sobald die Platine sitzt.
6. Schiebeschalter in seine Halterung: Er liegt quer, Knopf nach rechts,
   Lötfahnen nach links. Von vorne zwischen die beiden Leisten an der
   Rückwand legen und nach rechts schieben, bis der Knopf durch den
   Schlitz der rechten Seitenwand schaut. Von außen schalten: Er muss
   sauber rasten und darf nicht am Schlitz schleifen. Die Leisten nehmen
   die Schaltkraft auf; wer mag, setzt einen Tropfen Heißkleber links an
   den Schalterkörper.
7. Platine von oben in die Nuten schieben; der Taster gleitet dabei unter
   den Knopf. Knopf von außen drücken: Es muss klicken. Die Platine liegt
   jetzt am Schalter an und hält ihn in der Halterung.
8. Akku in den Schacht, Kabel über die Oberkante, einstecken.
9. Antenne unter den Deckel kleben, u.FL am XIAO einklicken. Deckel
   aufsetzen und verschrauben; er hält die Platine.
10. Station: Empfänger koppeln (siehe [station.md](station.md#pairing)),
   Nummer per Taster wählen (1,5 s halten, kurz drücken zählt hoch,
   1,5 s halten speichert) oder in der Weboberfläche setzen.

## Variante B (AA-Pack)

Eigene Anleitung mit Lochraster, Pufferschaltung und Pack:
[bauanleitung-empfaenger-b.md](bauanleitung-empfaenger-b.md).
