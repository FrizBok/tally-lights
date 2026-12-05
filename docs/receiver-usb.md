# Empfänger Variante B: USB-C mit AA-Wechselpack

Variante B hat keinen eingebauten Akku. Sie wird über USB-C aus einem
selbst gebauten 2 × AA-Pack versorgt. Ein Superkondensator überbrückt den
Packwechsel, das Tally leuchtet dabei weiter. ESP32, LEDs, Display und
Taster sowie der Drehschalter für die Nummer sind dieselben wie bei Variante A ([receiver.md](receiver.md)), und
auch die Firmware ist dieselbe. Umgeschaltet wird in der Empfänger-Konsole:

```
power pack          Variante B (power battery = Variante A)
packtime 300        erwartete Laufzeit eines Packs in Minuten (30-2400)
info                zeigt Puffer, Kondensatorspannung und Pack-Alter
```

## Schaltung

```
USB-C (5 V, CC1/CC2 je 5,1 kΩ nach GND)
  ├── LM66100 (ideale Diode 1) ─────────────┐
  └── LTC3225 (Lader, 75 mA, Ausgleich) ── 2 × 10 F in Reihe (5 F, 4,8 V)
                                             └── LM66100 (ideale Diode 2) ─┤
                                                                           │
                         Versorgungsschiene: 5 V mit Pack, 4,8 bis 1,5 V im Puffer
                           ├── Buck-Boost 3,3 V (Pololu S8V9F3) → XIAO 3V3, Display
                           └── Lichtleiste vorne + LED hinten (WS2812)
```

| XIAO-Pin | GPIO | Anschluss |
| --- | --- | --- |
| D0 | 1 | Kondensatorspannung über 2 × 100 kΩ (statt Akkuspannung bei Variante A) |
| D8 | 7 | USB-Eingangsspannung über 2 × 100 kΩ |
| 3V3 | – | 3,3 V aus dem Buck-Boost über Jumper J1 (zum Flashen über XIAO-USB ziehen); XIAO-5V bleibt frei |

Die übrigen Pins wie bei Variante A.

## Teile

| Teil | Beispiel |
| --- | --- |
| USB-C-Buchse, nur Strom | 6-polig, 2 × 5,1 kΩ an CC1/CC2 |
| Superkondensator | 2 × 10 F, 2,7–3,0 V, zylindrisch, niedriger ESR |
| Kondensator-Lader | LTC3225 (Ausgang auf 4,8 V, R_PROG 24 kΩ = 75 mA) |
| Ideale Dioden | 2 × LM66100 |
| Buck-Boost 3,3 V | Pololu S8V9F3 (Modul, 1,4–16 V Eingang) |
| Spannungsteiler | 2 × (100 kΩ + 100 kΩ) |

Keine Knopfzellen-Superkondensatoren (5,5 V, 1 F): Ihr Innenwiderstand ist
für 300 mA Last zu hoch.

## AA-Pack (selbst gebaut)

2 × AA-Halter, 5-V-Step-up Pololu U1V11F5 (startet ab 0,5 V),
USB-C-Buchse, Ein-Schalter, gedrucktes Gehäuse mit Clip. Ein eigenes Pack
schaltet bei kleinem Strom nicht ab wie viele fertige Powerbanks. Der
Zelltyp ist egal; nur `packtime` an die Zellen anpassen.

| Zellen | Laufzeit (Schätzung) | `packtime` |
| --- | --- | --- |
| Lithium (z. B. Energizer L91) | 10–11 h | 600 |
| NiMH 2000 mAh | 5–6 h | 300 (Standard) |
| Alkaline | 4–5 h | 240 |

## Verhalten

| Lage | Display unten | LEDs | Bridge / Weboberfläche |
| --- | --- | --- | --- |
| Pack steckt | „Pack 1:25“ (Laufzeit seit Einstecken), ab 80 % von `packtime` „TAUSCH“ | normal | „Pack ~70 %“ |
| Pack gezogen | blinkt „PUFFER 35s“ / „PACK EIN!“ | Tally bleibt, vorne auf ein Drittel gedimmt | „PUFFER“ rot, Hinweis oben |
| Kondensator unter 3,8 V | „LED AUS 60s“ | aus (WS2812 sonst unzuverlässig) | „PUFFER“ |
| Kondensator unter 2,0 V | aus | aus | offline |

- Erkennung: USB-Eingang unter 4,3 V heißt „Pack gezogen“. Jedes Einstecken
  gilt als neues Pack und setzt die Laufzeit auf 0.
- Puffer laut Rechnung: etwa 35 s mit LED, danach etwa 1 Minute nur Funk.
  Die Restzeit im Display ist eine Schätzung aus der Kondensatorspannung
  (5 F, 0,6 W mit LED, 0,4 W ohne) und wird beim Hardwaretest abgeglichen.
- Im Puffer schreibt die Firmware nichts in den Flash; Änderungen (z. B.
  Helligkeit) werden gespeichert, sobald wieder ein Pack steckt.
- Unter 2,0 V geht der ESP32 in den Tiefschlaf, wacht alle 2 s auf und
  startet normal, sobald wieder ein Pack steckt.
- Die Akkuprozent sind bei Variante B eine Schätzung aus der Zeit, nicht
  gemessen: Durch USB sieht der Empfänger die Zellspannung nicht.

Bauanleitung: [bauanleitung-empfaenger-b.md](bauanleitung-empfaenger-b.md).
