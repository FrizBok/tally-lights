# Funkprotokoll

Bridge und Empfänger sprechen ein eigenes, kleines Protokoll. Es ist
unabhängig vom Funkweg: heute ESP-NOW auf 2,4 GHz, später optional 868 MHz.
Die Implementierung steht in `lib/tally_core/src/radio_protocol.*`, das
Byte-Layout ist durch Unit-Tests festgeschrieben.

## Rahmen

Alle Mehrbyte-Felder sind Little Endian.

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 2 | Kennung `T` `L` |
| 2 | 1 | Protokollversion (1) |
| 3 | 1 | Typ: 1 Tally, 2 Status, 3 Befehl |
| 4 | 2 | Netz-ID; Pakete anderer Netze werden verworfen |
| 6 | 2 | Folgenummer |
| 8 | 1 | Länge der Nutzdaten n |
| 9 | n | Nutzdaten |
| 9+n | 2 | CRC-16/CCITT-FALSE über alles davor |

Ein Empfänger akzeptiert längere Nutzdaten als erwartet, damit spätere
Versionen Felder anhängen können.

## Tally (Bridge an alle, Broadcast)

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 1 | Flags; Bit 0: Bridge ist mit dem Mischer verbunden |
| 1 | 10 | 2 Bit pro Empfänger-Platz 1–40: 0 aus, 1 Preview, 2 Program, 3 reserviert (wird als aus gewertet) |

Platz 1 liegt in Bit 0–1 von Byte 1, Platz 4 in Bit 6–7, Platz 5 in Bit 0–1
von Byte 2 usw. Gesamtgröße 22 Byte.

**Sende-Takt:** Der komplette Zustand geht alle 100 ms raus. Ändert sich etwas,
sendet die Bridge sofort und noch zweimal im Abstand von 5 ms. Ein verlorenes
Paket ist damit spätestens nach 100 ms korrigiert.

## Status (Empfänger an Bridge, alle 2 s)

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 1 | Empfänger-Nummer (0 = nicht zugewiesen) |
| 1 | 2 | Akkuspannung in mV |
| 3 | 1 | Akku in % (255 = unbekannt) |
| 4 | 1 | Signalstärke des letzten Tally-Pakets in dBm (vorzeichenbehaftet) |
| 5 | 1 | Flags: Bit 0 USB-Strom, Bit 1 lädt, Bit 2 Verbindung war kürzlich weg |
| 6 | 2 | Firmware-Version (Major << 8 \| Minor) |
| 8 | 1 | Helligkeit der Front-LED 0–255 |

## Befehl (Bridge an einen Empfänger)

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 6 | MAC-Adresse des Ziels |
| 6 | 1 | Befehl: 1 Identifizieren, 2 Nummer setzen, 3 Helligkeit setzen |
| 7 | 1 | Argument (Sekunden, Nummer oder Helligkeit) |

## Anzeige am Empfänger

| Lage | Vorne (Publikum) | Hinten (Kameramann) |
| --- | --- | --- |
| Program | rot | rot |
| Preview | aus (optional grün) | grün |
| aus | aus | aus |
| Funk länger als 2 s weg | aus | blau blinkend, 2 Hz |
| Bridge hat Mischer verloren | aus | gelb blinkend, 1 Hz |
| Identifizieren | weiß blinkend, 4 Hz | weiß blinkend, 4 Hz |

Vorne erscheint nie eine Warnung, damit das Publikum nicht irritiert wird und
nie ein veraltetes Rot leuchtet.
