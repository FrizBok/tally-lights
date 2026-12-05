# Gehäuse zum Drucken: Empfänger A und Station

Parametrische OpenSCAD-Modelle mit allen Modulen in echten Maßen, die
exportierten Druckdateien und Vorschaubilder. Grundlage sind der
[Gehäuseentwurf Tally](https://claude.ai/artifact/9MfLMRgp1LgNV6rhunUhZj), der
[Gehäuseentwurf Station](https://claude.ai/artifact/W1dGxT6QVNKt9C9vrB2KwJ),
[bauanleitung-empfaenger.md](../../docs/bauanleitung-empfaenger.md) und
[station-bau.md](../../docs/station-bau.md).

**Vor dem ersten Druck die mit `MESSEN` markierten Maße oben in den
`.scad`-Dateien am echten Teil prüfen** (Liste unten), dann `python3 build.py`.
Die STL-Dateien im Ordner `stl/` sind mit den Werten aus den Datenblättern
erzeugt.

| Datei | Inhalt |
| --- | --- |
| `tally-a.scad` | Empfänger A: Gehäuse, Deckel, Diffusor, Tasterknopf |
| `station.scad` | Station: Wanne, Haube, Frontblende, Rackohren, 19″-Verbinder |
| `build.py` | exportiert STL/3MF, prüft Kollisionen, rendert die Bilder |
| `stl/` | druckfertige Teile, `tally-a.3mf` = eine Druckplatte |
| `img/` | Ansichten, Explosion, Schnitte |

## Empfänger A (76 × 43 × 42 mm)

![Tally A vorne](img/tally-a-vorne.png)
![Tally A hinten](img/tally-a-hinten.png)
![Tally A Explosion](img/tally-a-explosion.png)
![Tally A Schnitt](img/tally-a-schnitt.png)
![Tally A Schnitt XIAO](img/tally-a-schnitt-xiao.png)
![Tally A rechte Seite: Ladebuchse mit Blitz, Schiebeschalter](img/tally-a-rechts.png)
![Tally A linke Seite: XIAO-Buchse mit Code-Symbol](img/tally-a-links.png)

Platz für jedes Modul: LiPo 68 × 36 × 11 hochkant mit 0,6 mm Luft rundum,
Lochraster 70 × 30 in Führungsnuten 1,7 mm (1,7 tief), XIAO mit USB-C links,
TP4056 mit USB-C rechts (beide Durchbrüche hochkant 10 × 4,4), Boost,
OLED auf vier Stiften hinter dem Fenster 23 × 12, Rück-LED Ø 5,
Lichtleiste auf der Trennwand 8 mm hinter dem Diffusor, FPC-Antenne in einer
0,3-mm-Mulde unter dem Deckel, 6×6-Taster auf der Platinen-Rückseite mit
gedrucktem Knopf durch die Rückwand (Öffnung Ø 6,6, Knopf 0,5 mm versenkt,
der Kragen innen hält ihn), 1/4″-Gewinde im Boden mit ARRI-Passstiftlöchern.

### ARRI-Passstiftlöcher am 1/4″-Gewinde

![Tally A von unten](img/tally-a-unten.png)

Nach ARRI „Pin-Lock Standard“ für 1/4″-20: zwei Stifte Ø 3 auf einem
Lochkreis Ø 10,4 mm, Loch Ø 3 E7, mindestens 5,2 mm tief; die Stifte am
Zubehör stehen höchstens 4,8 mm vor. Hier liegen die Löcher links und
rechts vom Gewinde (quer zum Gehäuse; nach vorne wäre die Wand zu nah),
6 mm tief, der Dom ist dafür 18 mm breit. Abschaltbar mit `ARRI_PINS`.

Der Haken: Ein 1/4″-Einschmelzeinsatz hat Ø 8,7 mm, zwischen Gewindemitte
und Stiftloch sind aber nur 3,6 mm. Der Einsatz ragt also etwa 0,7 mm in
beide Löcher. ARRI-Teile haben das Gewinde direkt im Metall. Lösung: Loch
Ø 3,0 drucken, Einsatz einschmelzen, danach mit einem Ø-3,0-Bohrer 6 mm
tief nachbohren; Messing bohrt sich leicht, und der Stift sitzt danach zum
Teil im Messing, was eher stabiler ist.

### Ein/Aus: Schiebeschalter in einer gedruckten Halterung

![Schnitt durch den Schiebeschalter](img/tally-a-schnitt-schalter.png)

Der vorhandene Schiebeschalter (1P2T, 12,7 × 6,6 × 13,2 mm, Knopf 5 mm)
passt nicht auf die Lochrasterplatte: Seine Lötfahnen sind flach
(6,8 × 1,3 mm) und haben nicht das 2,54-mm-Raster. Er wird deshalb **nicht
auf die Platine gelötet**, sondern sitzt rechts hinter der Platine in einer
Halterung, die mit dem Gehäuse gedruckt wird:

- Er liegt quer, der Knopf zeigt nach rechts durch einen Schlitz in der
  Seitenwand (3,6 × 7,6 mm) und steht etwa 1,4 mm vor. Ein 1,5-mm-Rahmen an
  der Seitenwand füllt den Abstand und führt den Knopf.
- Zwei Leisten an der Rückwand halten ihn oben und unten; sie nehmen die
  Schaltkraft auf. Nach vorne hält ihn die Hauptplatine, die direkt davor
  in den Nuten steckt. Die Nut ist an der Stelle ausgespart.
- Die geraden Lötfahnen zeigen nach innen zur Platine. Zwei rote Litzen
  (je 40 mm, Schrumpfschlauch) gehen von der Mitte zur Ladeplatine OUT+ und
  von einer äußeren Fahne zum Boost-Eingang.

Warum so: kein Bohren und Feilen, der Schalter sitzt fest, ohne Kleber,
und die Platine bleibt wie sie ist. Einsetzen: von vorne zwischen die
Leisten legen, nach rechts schieben, bis der Knopf im Schlitz sitzt, dann
die Platine einschieben.

### Verschluss: Empfehlung M2-Einschmelzmuttern + Schrauben

Ich empfehle für die Tallys dasselbe wie für die Station: **4 × M2
Einschmelzmutter (kurz, Ø 3,6 × 3 mm) und 4 × M2 × 6 Senkkopf (DIN 965)**.

- Der Deckel wird geöffnet, um den Akku zu tauschen oder den Stecker zu
  ziehen. Gewindeeinsätze halten Hunderte Zyklen, Schnapphaken aus PETG
  ermüden und sitzen nach einigen Öffnungen locker.
- Das Tally hängt an der Kamera und bekommt Stöße. Ein Deckel, der
  aufspringt, legt einen LiPo frei. Schrauben halten sicher.
- Der Deckel drückt die Platine in die Nuten und hält den Diffusor. Das
  braucht festen Druck an allen Ecken.
- M2 statt M2,5: In den Ecken neben dem Akku und dem Diffusor ist nur Platz
  für Dome Ø 5,6. Für M2,5 wäre die Wand um den Einsatz zu dünn.

Alternative als Parameter: `CLOSURE = "snap"` in `tally-a.scad` erzeugt vier
Schnapphaken an den Seiten statt der Schrauben, vorne mit Hebelschlitz zum
Öffnen (flacher Schraubendreher). Spart Schrauben und Werkzeug, hält aber
schwächer.

## Station (170 × 130 × 40 mm)

![Station vorne](img/station-vorne.png)
![Station Explosion](img/station-explosion.png)
![Station offen](img/station-offen.png)
![Station hinten](img/station-hinten.png)
![Station Schnitt](img/station-schnitt.png)
![Station im 10-Zoll-Rack](img/station-rack-10zoll.png)

Drei Teile: **Wanne** (unten, 14 mm), **Haube** (26 mm) und **Frontblende**,
die in Nuten der Seitenwände steckt und von Wanne und Haube eingefasst wird.
Die Haube wird mit 4 × M3 von unten durch die Wanne verschraubt, die Blende
mit 2 × M3 von unten. Ein Zentrierrand der Wanne führt die Haube.

Platz für jedes Modul: Display-Modul 51,2 × 27,3 in zwei Führungen hinter dem
Fenster 44,5 × 24,5 (erhabener Rahmen 66 × 34), Drehgeber EC11 mit Mulde Ø 22
für den Knopf, Ringtaster Ø 12, Bedienplatine 61 × 30,5 in zwei Nutsäulen mit
Rippe in der Haube, Wannenstecker J1 mit IDC-Buchse, Olimex auf 4 Domen
(RJ45 bündig hinten), Ausschnitte für RJ45, USB-C-Einbaubuchse und
SMA-Buchse (mit Abflachung), Lüftungsschlitze über dem PoE-Teil, links
66 × 76 mm frei, Bossen für Rackohren und den 19″-Verbinder, Mulden für die
Gummifüße.

**Rackohren** (je ein linkes und ein rechtes): 10″ (42 mm), 19″ für eine
Station (156 mm mit Versteifung) und 19″ für zwei Stationen (70 mm, dazu der
Verbinder unten hinten). Die Box sitzt mittig in 1 HE, Langlöcher 10 × 6,4 in
6,35 und 38,1 mm Höhe.

## Drucken

| Teil | Material | Lage auf dem Bett | Stützen | Hinweis |
| --- | --- | --- | --- | --- |
| Tally-Gehäuse | PETG oder ASA, dunkel | Boden unten | keine | Lichtkammer innen weiß, falls Mehrfarbdruck; sonst weiß lackieren oder Alufolie |
| Tally-Deckel | PETG/ASA | so wie exportiert (Oberseite unten) | keine | |
| Diffusor | PETG transparent/natur, oder opales Acryl 2 mm | Sichtseite unten | keine | 2 Wände, 100 % Füllung; erst eine Probe |
| Tasterknopf | PETG | Kragen unten | keine | Ø 8 × 3,9, Schaft Ø 6 |
| Station Wanne | PETG/ASA | Boden unten | keine | Kopfsenkungen sind unten offen |
| Station Haube | PETG/ASA | Oberseite unten | keine | |
| Station Blende | PETG/ASA | stehend auf der Unterkante | keine | Brim 5 mm; Sichtseite wird glatt |
| Rackohren | PETG | Frontplatte unten | keine | 4 Wände, 40 % Füllung |
| 19″-Verbinder | PETG | flach | keine | |

Allgemein: 0,4-mm-Düse, 0,2 mm Schichthöhe, 3 Wände, 20–25 % Füllung,
Rand um Einschmelzlöcher mindestens 3 Wände. Druckt ohne Stützen; die
größten Überhänge (Dome unter dem Deckel, Zentrierrand) sind mit 40–45°
angeschrägt.

### Gewindeeinsätze und Schrauben

| Wo | Einsatz | Loch | Schraube | Stück |
| --- | --- | --- | --- | --- |
| Tally Deckel | M2 kurz, Ø 3,6 × 3 | Ø 3,2 × 4 | M2 × 6 Senkkopf DIN 965 | 4 |
| Tally Boden | 1/4″-20 kurz, Ø 8,7 × 6,4 (z. B. CNC Kitchen) | Ø 8,1 × 7 | Stativschraube | 1 (danach ARRI-Stiftlöcher Ø 3,0 nachbohren) |
| Station Haube | M3, Ø 4,6 × 4–5,7 | Ø 4,0 × 6 | M3 × 8 Linsen-/Zylinderkopf, von unten | 4 |
| Station Blende | M3 | Ø 4,0 × 5,5 | M3 × 8 Senkkopf DIN 7991, von unten | 2 |
| Station Olimex | M3 | Ø 4,0 | M3 × 6 | 4 |
| Station Rackohren (seitlich) | M3 | Ø 4,0 × 6 | M3 × 8 Linsenkopf | 4 |
| Station 19″-Verbinder (Boden) | M3, nur bei zwei Stationen | Ø 4,0 × 6 | M3 × 8 Senkkopf | 2 je Station |

Einsätze mit Lötspitze und Einsatz-Aufsatz bei 220–240 °C (PETG) senkrecht
einschmelzen, bis sie 0,2 mm unter der Oberfläche sitzen. Immer vor dem
Einbau der Elektronik, beim Tally nie mit Akku im Gehäuse.

## Vor dem Druck messen

| Maß | Parameter | Angenommen | Folge, wenn falsch |
| --- | --- | --- | --- |
| Tally: Lochabstand OLED-Eckbohrungen | `OLED_HOLE_DX/DZ` | 23,5 × 23,8 | Stifte treffen nicht |
| Tally: Lage Fenster auf dem OLED-Glas | `OLED_WIN_DZ` | 3,4 mm unter Modulmitte | Bild sitzt schief im Fenster |
| Tally: Glasdicke OLED | `OLED_GLASS_T` | 1,8 | Abstand Stift-Schulter |
| Tally: Bauhöhe 6×6-Taster inkl. Stößel | `BTN_H` | 4,3 | Knopflänge wird daraus berechnet; falsch = Knopf drückt dauernd oder hat Spiel |
| Tally: Schiebeschalter Körper (ohne Knopf), Knopf, Schiebeweg | `SW_BODY`, `SW_KNOB`, `SW_TRAVEL` | 8,2 × 6,6 × 12,7; Knopf 5 × 3 × 3; 4 mm | Schalter klemmt oder wackelt in der Halterung, Schlitz zu kurz |
| Tally: LiPo | `BAT` | 68 × 11 × 36 | Schacht zu eng |
| Station: Bohrbild Olimex (ab Rev. K) | `OLI_HOLES` | 3 mm vom Rand, 22 × 77 mm | Dome treffen nicht |
| Station: Display-Modul, Dicke, Sichtfläche | `DISP_MOD`, `DISP_T`, `DISP_ACTIVE_DX/DZ` | 51,2 × 27,3, 3,4 | Führungen klemmen, Bild nicht mittig |
| Station: EC11 Körperhöhe, Halslänge | `ENC_BODY`, `ENC_BUSH` | 6,5 / 7 | Lage der Bedienplatine (wird daraus berechnet) |
| Station: Ringtaster Körper | `PWR_BODY` | Ø 14 × 25 | Abstand zur rechten Nutsäule (0,2 mm) |
| Station: USB-C-Einbaubuchse | `USBC_CUT`, `USBC_SCREW_DX` | 9,8 × 3,8, ohne Schraublöcher | Ausschnitt anpassen |

## Was sich gegenüber dem Entwurf geändert hat

- **Tally, Rückwand glatt:** Der Drehschalter für die Nummer ist entfallen
  (Nummer nur noch per Taster oder Weboberfläche), damit auch Mulde, Kragen
  und Skalentasche.
- **Tally, Taster in der Rückwand:** Der Taster sitzt auf der Hauptplatine
  (wo vorher der Drehschalter war), der Knopf geht durch die Rückwand. Die
  Taster-Fassung im Deckel ist entfallen.
- **Tally, ARRI-Passstiftlöcher** am 1/4″-Gewinde, Dom 18 statt 14 mm
  breit (siehe oben).
- **Tally, Buchsen beschriftet:** Blitz neben der Ladebuchse, „</>“ neben
  der XIAO-Buchse, 4 mm hoch, 0,5 mm vertieft, zum Ausmalen mit weißem
  Lackstift. Abschaltbar mit `LABEL_CHG` und `LABEL_DATA`, Größe
  `LABEL_H`, Tiefe `LABEL_D` in `tally-a.scad`.
- **Tally, Schiebeschalter in einer gedruckten Halterung** an der rechten Seitenwand, mit Litzen statt auf der Platine
  (siehe oben).
- **Tally, Deckelschrauben M2** statt M2,5 (siehe oben).
- **Station, Bedienplatine** steht 13,5 mm statt 16,5 mm hinter der Front,
  damit der 7-mm-Gewindehals des Drehgebers 2,5 mm vorne herausschaut und
  die Mutter greift. Der Abstand wird aus den Drehgeber-Maßen berechnet.
- **Station, Frontblende** steckt zwischen den Seitenwänden in Nuten, ein
  1,5-mm-Rahmen läuft rundum. Sie wird stehend gedruckt, damit der erhabene
  Displayrahmen ohne Stützen geht.
- **Station, Olimex** 6,5 mm über dem Boden (Dome 4 mm), damit kurze
  M3-Einsätze greifen.

## Selbst erzeugen

```
sudo apt install openscad xvfb      # OpenSCAD 2021.01 reicht
pip install trimesh networkx rtree shapely matplotlib
python3 build.py                    # STL, 3MF, Kollisionsprüfung, Bilder
python3 build.py --check            # nur prüfen, ob ein Modul im Gehäuse steckt
openscad tally-a.scad               # interaktiv, PART und CLOSURE oben ändern
```

Die Kollisionsprüfung schneidet jedes Modul mit allen Druckteilen. Erlaubt
sind nur Berührungen und die gewollten Sitze (OLED auf den Stiften,
1/4″-Einsatz im Loch).
