# Station bauen: Lochraster, Verdrahtung, Einbau

Bauanleitung für die Station im flachen Gehäuse (170 × 130 × 40 mm, Entwurf
mit Explosionszeichnung und Maßen im Gehäuse-Artefakt). Druckdateien,
Druckhinweise und Einsätze: [hardware/gehaeuse](../hardware/gehaeuse/README.md). Bedienung, Pinbelegung
und Firmware-Einstellungen stehen in [station.md](station.md).

## Aufbau in Kürze

- **Frontblende:** Display-Modul in zwei senkrechten Führungsnuten hinter dem
  Fenster, Ringtaster (12 mm, tastend) mit Mutter, Loch für den Drehgeber.
- **Bedienplatine:** Lochraster 61 × 30,5 mm (24 × 12 Löcher), steht in zwei
  **Führungsnuten** (Säulen 5 × 6,6 mm, Nut 1,8 × 2 mm, 13,5 mm hinter der
  Front). Drehgeber vorne, alles andere hinten. Eine Rippe im Deckel hält sie
  unten.
- **Olimex:** auf 4 Domen, RJ45 bündig hinten, beginnt 30 mm hinter der Front.
- **Rückwand:** SMA (2,4 GHz), RJ45 mit PoE, USB-C (nur Versorgung).

## Tisch und Rack

Kein Stativgewinde: auf dem Tisch steht die Station auf vier Gummifüßen. Für
ein Rack (1 HE, die Box ist 40 mm hoch) schraubt man seitlich gedruckte
Rackohren an: PETG-Winkel, 3 mm, Lasche 60 mm an der Seite mit 2 × M3 in die
Seitenbossen der Wanne, Frontplatte bündig mit der Blende, Langlöcher
10 × 6,4 mm für M6 in 6,35 und 38,1 mm Höhe. Im Rack die Füße abziehen.

| Rack | Ohr je Seite | Lochmitte ab Box |
| --- | --- | --- |
| 10″ (Front 254 mm, Lochabstand 236,5 mm) | 42 mm | 33,3 mm |
| 19″, eine Station (Front 482,6 mm, Lochabstand 465,1 mm) | 156 mm mit Versteifungsrippe | 147,6 mm |
| 19″, zwei Stationen nebeneinander (2 mm Fuge) | 70 mm, dazu ein Verbinder hinten unten | 61,6 mm |

Einbautiefe ab Frontschiene etwa 130 mm plus 40 mm für die Stecker.

## Bedienplatine

![Lochraster-Layout](img/station-lochraster.svg)

Blick von vorne auf die Lötseite. Die äußere Lochspalte links und rechts
bleibt frei, sie steckt in der Nut. Der Drehgeber S1 sitzt vorne, alle
anderen Bauteile stecken von hinten. Verdrahtet wird auf der Lötseite mit
isoliertem Schaltdraht, nie unter dem Drehgeber durch. Maßgeblich ist die
Liste der Verbindungen; die Zeichnung zeigt die Lage.

| Bauteil | Wert | Hinweis |
| --- | --- | --- |
| J1 | Wannenstecker 2×5, gerade, RM 2,54, THT (z. B. ASSMANN AWH 10G-0202-T) | Flachband zur UEXT-Buchse, Nase nach oben, Pin 1 oben rechts (von vorne) |
| J2 | Stiftleiste 1×8 | Display: GND, VCC, SCL, SDA, RES, DC, CS, BLK |
| J3 | Stiftleiste 1×4 | Ringtaster: C, NO, +, − |
| J4 | Stiftleiste 1×2 | 5 V und BLK von der Olimex |
| S1 | Drehgeber EC11 mit Taster | stehend, Gewindehals M7, Welle 20 mm; Laschen abkneifen oder Löcher auf 2 mm aufbohren |
| Q1 | BC547 (oder BC337) | flache Seite nach unten; schaltet den LED-Ring |
| R1 | 1 kΩ | Basiswiderstand |
| R2 | 100 Ω | Vorwiderstand LED-Ring (3-V-LED ohne eingebauten Widerstand) |
| R3 | 10 kΩ | Display-RST an 3,3 V |
| C1, C3 | 100 nF | Entstörung 3,3 V; Reset-Verzögerung |
| C2 | 10 µF | Puffer 3,3 V, Plus an 3,3 V |

### Verbindungen

| Leitung | verbindet |
| --- | --- |
| 3,3 V | J1-1, C2+, C1, R3, J2-VCC |
| GND | J1-2, C2−, C1, C3, J2-CS, J2-GND, Drehgeber C und S2, Q1-E, J3-C |
| GPIO 4 → Ring | J1-3 an R1; R1 andere Seite an Q1-B |
| GPIO 36 Rad-Taster | J1-4 an Drehgeber S1 |
| GPIO 16 Rad B | J1-5 an Drehgeber B |
| GPIO 13 Rad A | J1-6 an Drehgeber A |
| GPIO 15 DC | J1-7 an J2-DC |
| GPIO 2 SDA | J1-8 an J2-SDA |
| GPIO 14 SCL | J1-9 an J2-SCL |
| GPIO 5 Ein/Aus | J1-10 an J3-NO |
| +5 V | J4-5V an R2 |
| LED + | R2 an J3-L+ |
| LED − | J3-L− an Q1-C |
| BLK | J4-BLK an J2-BLK |
| RST | J2-RES, R3, C3 |

CS des Displays liegt fest an GND (die Firmware arbeitet ohne CS). Dreht das
Rad falsch herum, A und B tauschen.

## Kabel

| Kabel | von | nach | Farben | Länge | Hinweis |
| --- | --- | --- | --- | --- | --- |
| Flachband 10-pol., 2 × IDC-Buchse 2×5 (Olimex CABLE-IDC10-15cm) | Olimex UEXT | J1 | grau, rote Ader = Pin 1 | 150 mm | Pin 1 an beiden Enden auf derselben Seite (Dreieck am Stecker) |
| Display-Kabel 8-adrig, Dupont Buchse–Buchse | J2 | Display-Modul | GND schwarz, VCC rot, SCL gelb, SDA grün, RES weiß, DC blau, CS grau, BLK violett | 100 mm | am Modul nach dessen Beschriftung stecken, die Reihenfolge der Pins ist je Modul anders |
| Ringtaster, 4 Litzen mit 1×4-Dupontbuchse | Taster-Fahnen | J3 | C schwarz, NO braun, + rot, − blau | 120 mm | an die Fahnen löten, Schrumpfschlauch; C/NO/+/− steht am Taster |
| 5 V | Olimex EXT1 Pin 1 (+5V) | J4 5V | rot | 150 mm | 1-pol. Stift einlöten oder Draht direkt |
| Hintergrundlicht | Olimex EXT2 Pin 5 (GPIO 33) | J4 BLK | violett | 150 mm | wie 5 V |
| USB | Olimex Micro-USB | USB-C-Buchse hinten | – | 150 mm | Winkelstecker |
| Antenne | Olimex U.FL | SMA-Buchse hinten | – | 150 mm | U.FL nur senkrecht aufdrücken |

Die Leisten EXT1/EXT2 der Olimex sind je nach Ausführung nicht bestückt: dann
einen einzelnen Stift einlöten oder den Draht direkt anlöten. EXT1 Pin 1 ist
+5 V (bei PoE und bei USB vorhanden), EXT2 Pin 5 ist GPIO 33.

## Kabelführung

| Kabel | Weg |
| --- | --- |
| Flachband | vom UEXT der Olimex nach vorne, flach über die Olimex, ein 45°-Knick, auf J1 an der Rückseite der Bedienplatine |
| Display-Kabel | von J2 (links unten) links um die Führungssäule herum nach vorne zum Display; nicht über die Oberkante, dort drückt die Rippe des Deckels |
| Ringtaster | rechts: vom Taster kurz auf J3, am rechten Ende der Platine |
| 5 V und BLK | von den EXT-Leisten der Olimex zusammen nach vorne auf J4, mit dem Flachband zusammen binden |
| USB | von der Micro-USB vorne an der Olimex links vorbei auf dem Boden nach hinten zur USB-C-Buchse |
| Antenne | hinten oben, kurzer Pigtail von U.FL zur SMA-Buchse |

## Einbaureihenfolge

1. Drucken: Wanne, Haube und Frontblende ([Druckdateien](../hardware/gehaeuse/README.md)). Einschmelzmuttern setzen: 4 × M3 in die Domen der Olimex (Bohrbild an der Platine abnehmen und `OLI_HOLES` vor dem Druck anpassen), 4 × M3 unten in die Säulen der Haube, 2 × M3 unten in die Blende, 4 × M3 in die Seitenbossen für die Rackohren (auch wenn sie erst später kommen).
2. Lochraster auf 24 × 12 Löcher (61 × 30,5 mm) zuschneiden, Kanten glatt feilen und in die zwei Führungsnuten stecken: sie soll leicht gleiten, ohne zu wackeln. Die äußere Lochspalte links und rechts bleibt frei, sie steckt in der Nut.
3. Bestücken von hinten: J1 (2×5-Wannenstecker, Nase nach oben), J2 (1×8 Stifte), J3 (1×4), J4 (1×2), Q1 (flache Seite nach unten), R1–R3, C1–C3. Lage siehe Layout.
4. Drehgeber S1 von vorne einsetzen, Welle nach vorne. Die zwei Haltelaschen abkneifen oder die Löcher auf 2 mm aufbohren; er hält über seine Mutter in der Blende.
5. Verdrahten auf der Lötseite nach der Liste der Verbindungen, mit isoliertem Schaltdraht 0,14–0,25 mm². Kein Draht unter dem Drehgeber durch.
6. Prüfen ohne Strom: kein Durchgang 3,3 V–GND und 5 V–GND; jede Leitung von J1 bis zu ihrem Ziel durchpiepen.
7. Olimex vorbereiten: an EXT1 Pin 1 (+5V) und EXT2 Pin 5 (GPIO 33) je einen Stift oder Draht anlöten. Firmware per USB aufspielen, solange die Platine noch frei liegt.
8. Rückwand: SMA-Buchse und USB-C-Buchse einschrauben. Olimex auf die Domen schrauben, Antennen-Pigtail und USB-Winkelkabel aufstecken und nach Kabelführung legen.
9. Frontblende vorbereiten: Display-Modul von oben in die zwei Nuten hinter dem Fenster schieben, Ringtaster von vorne durchstecken und hinten mit der Mutter festziehen.
10. Bedienplatine von oben in die Führungsnuten der Wanne schieben. Flachband auf J1 und UEXT, Display-Kabel auf J2, Taster auf J3, 5 V/BLK auf J4.
11. Blende von vorne ansetzen (Welle durch das Loch) und von unten mit 2 × M3 an der Wanne festschrauben. Mutter des Drehgebers vorne anziehen, Knopf aufstecken.
12. Kabel ordnen, Deckel aufsetzen: die Rippe im Deckel hält die Bedienplatine in den Nuten. 4 × M3 von unten.
13. Erster Start über USB-C mit seriellem Monitor: Startseite erscheint, Ring leuchtet. Bild schwarz: kTftSpiMode auf 0; Bild auf dem Kopf: kTftRotation auf 3; Rad dreht falsch herum: A und B tauschen.

## Teile zusätzlich zur Station

- Lochrasterplatine 2,54 mm, 1,6 mm, doppelseitig, mindestens 61 × 30,5 mm (24 × 12 Löcher): aus einer Platte 5 × 7 cm oder größer zuschneiden (siehe [Lochrasterplatten kaufen](bauanleitung-empfaenger.md#lochrasterplatten-kaufen)). Die 3 × 7 cm Platte der Empfänger reicht nicht, sie hat nur 10 Reihen.
- Wannenstecker 2×5 gerade, RM 2,54, THT (z. B. ASSMANN AWH 10G-0202-T oder „Wannenstecker 10-polig gerade“), Stiftleisten 1×8, 1×4, 1×2
- Drehgeber EC11 mit Taster, Knopf Ø 17 mm für 6-mm-Welle
- 12-mm-Metalltaster mit LED-Ring, **tastend** (momentary), LED grün 3 V
- BC547, Widerstände 1 kΩ, 100 Ω, 10 kΩ, Kondensatoren 2 × 100 nF, 10 µF
- Flachbandkabel 10-polig mit 2 IDC-Buchsen 2×5, ca. 150 mm: Olimex CABLE-IDC10-15cm (UEXT-Ersatzkabel)
- Dupont-Kabel 8-adrig Buchse–Buchse ca. 100 mm, 1×4-Dupontbuchse
- isolierter Schaltdraht 0,14–0,25 mm², Schrumpfschlauch
- Einschmelzmuttern M3 (14, bei zwei Stationen im 19″-Rack 2 mehr je Station), Schrauben M3 × 8 (10, davon 2 Senkkopf für die Blende), M3 × 6 (4, Olimex), 4 Gummifüße Ø 12
