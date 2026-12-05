# Skala 1–16 und Knopf für den Drehschalter

Für den Hex-Drehschalter ECE ERD216RSZ an der Rückwand der Empfänger A und
B: ein Skalenring mit den Nummern 1–16 und eine Knopfkappe mit Zeiger für
die Riffelachse.

![Skala](../../docs/img/drehschalter-skala.png)

| Datei | Inhalt | Drucken |
| --- | --- | --- |
| `skala-zweifarbig.3mf` | Ring und Schrift als zwei Körper | Mehrfarbdrucker: Ring dunkel, Schrift weiß |
| `skala-ring.stl` | Ring mit eingelassener Schrift (0,4 mm tief) | einfarbig dunkel, Schrift danach mit weißem Lackstift ausfüllen |
| `skala-schrift.stl` | nur die Schrift | zweiter Körper zur 3MF |
| `knopf.stl` | Knopfkappe Ø 11 × 4 mm mit Zeigerkerbe | Öffnung nach unten |
| `make_stl.py` | erzeugt alle Dateien, Maße oben im Skript | `python3 make_stl.py` |

## Ist das nicht zu klein?

Der Ring hat außen 21,6 mm, die Ziffern sind 1,9 mm hoch. Das ist die
Grenze für FDM, aber lesbar, wenn die Skala **mit der Schrift nach unten**
auf dem Druckbett liegt (glatte Oberfläche, scharfe Kanten). Empfohlen:

- 0,4-mm-Düse, erste Schicht 0,2 mm, langsame erste Schicht.
- Am schärfsten wird es zweifarbig (3MF) oder mit 0,2-mm-Düse.
- Wird es zu klein: im Skript `NUR_UNGERADE = True` setzen (nur 1, 3,
  5 … 15, Striche für alle) oder `SCHRIFT_H` vergrößern, dann aber auch
  `RING_AUSSEN`.

Größer geht der Ring nicht: Bei A liegt links das Display-Fenster, unten
der Gehäuseboden; bei B ist rechts die Seitenwand. Die genaue Nummer zeigt
ohnehin das Display, sobald man dreht.

## Einbau

1. Das Gehäuse bekommt um die Mulde (Ø 13) eine Tasche Ø 22 × 1,2 mm für den
   Ring. Ring mit etwas Sekundenkleber einsetzen, die „1“ nach oben.
2. **Achse messen.** Das Skript nimmt 6,0 mm an und bohrt 0,1 mm enger
   (Presssitz auf der Riffelung, der Schlitz federt). Erst einen Probeknopf
   drucken; sitzt er zu locker oder zu fest, `ACHSE_D` / `ACHSE_SPIEL`
   anpassen.
3. Achse so kürzen, dass der Knopf bündig mit der Rückwand abschließt.
4. Schalter auf Stellung 0 drehen: Das Display zeigt Nummer 1, die Konsole
   `dial: position 0 = number 1`. Knopf so aufdrücken, dass der Zeiger auf
   die „1“ zeigt. Die Riffelung erlaubt jeden Winkel.
5. Einmal durchdrehen: Zeiger und Display müssen übereinstimmen. Laufen die
   Zahlen falsch herum, im Skript `RICHTUNG = -1` setzen und den Ring neu
   drucken.

Jede Raste ist 22,5°. Die Firmware übernimmt die Nummer 300 ms nach dem
letzten Drehen.
