# Funkprotokoll

Bridge und Empfänger sprechen ein eigenes, kleines Protokoll. Es ist
unabhängig vom Funkweg: ESP-NOW auf 2,4 GHz (Station) oder UDP im WLAN
(PC-Hub, Port 7468, ein Rahmen pro Datagramm), später optional 868 MHz.
Die Implementierung steht in `lib/tally_core/src/radio_protocol.*`, das
Byte-Layout ist durch Unit-Tests festgeschrieben.

## Rahmen

Alle Mehrbyte-Felder sind Little Endian.

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 2 | Kennung `T` `L` |
| 2 | 1 | Protokollversion (3) |
| 3 | 1 | Typ: 1 Tally, 2 Status, 3 Befehl, 4 Pair-Angebot, 5 Pair-Anfrage, 6 Pair-Bestätigung |
| 4 | 2 | Netz-ID; Pakete anderer Netze werden verworfen (0 = Pairing) |
| 6 | 2 | Folgenummer |
| 8 | 1 | Länge der Nutzdaten n |
| 9 | n | Nutzdaten |
| 9+n | 4 | Signatur: die ersten 4 Byte von HMAC-SHA256(Schlüssel, Byte 0 bis 9+n−1) |
| 13+n | 2 | CRC-16/CCITT-FALSE über alles davor |

Jede Station hat eine eigene Netz-ID und einen eigenen 16-Byte-Schlüssel
(beim ersten Start zufällig erzeugt). Pakete mit falscher Signatur werden
verworfen, auch wenn Netz-ID und CRC stimmen. Pairing-Pakete laufen auf
Netz 0 mit dem Schlüssel aus lauter Nullen. Version 1 (ohne Signatur) wird
nicht mehr verstanden. Version 3 (Firmware 0.11) hat im Tally-Paket das
Bank-Byte dazubekommen; Station und Empfänger brauchen beide Firmware 0.11.

Ein Empfänger akzeptiert längere Nutzdaten als erwartet, damit spätere
Versionen Felder anhängen können.

## Tally (Bridge an alle per Broadcast, Hub an jeden einzeln per Unicast)

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 1 | Flags; Bit 0: Bridge ist mit dem Mischer verbunden |
| 1 | 1 | Bank der Station: 1 = Kameras 1–16, 2 = 17–32, 3 = 33–48 |
| 2 | 4 | 2 Bit pro Empfänger-Platz 1–16: 0 aus, 1 Preview, 2 Program, 3 reserviert (wird als aus gewertet) |
| 6 | 2 | optional (ab 0.12): Zeitstempel, untere 16 Bit der Millisekunden-Uhr des Senders |

Platz 1 liegt in Bit 0–1 von Byte 2, Platz 4 in Bit 6–7, Platz 5 in Bit 0–1
von Byte 3 usw. Gesamtgröße 21 Byte, mit Zeitstempel 23 Byte. Empfänger vor
0.12 ignorieren den Zeitstempel. Der Empfänger zeigt
(Bank − 1) × 16 + Platz als Kameranummer an.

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
| 9 | 6 | ab 0.12: MAC des Empfängers (UDP verrät dem Hub den Absender nicht) |
| 15 | 2 | ab 0.12: Echo des letzten Zeitstempels (gültig, wenn Flag-Bit 6 gesetzt) |
| 17 | 2 | ab 0.12: wie lange das Echo beim Empfänger lag, in ms |

Weitere Flag-Bits: Bit 3 AA-Pack (Variante B), Bit 4 auf Puffer, Bit 5 über
WLAN verbunden, Bit 6 Echo gültig. Der Sender rechnet die Laufzeit hin und
zurück als (jetzt − Echo − Liegezeit), jeweils in 16 Bit, und zeigt sie in
der Weboberfläche.

## Befehl (Bridge an einen Empfänger)

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 6 | MAC-Adresse des Ziels |
| 6 | 1 | Befehl: 1 Identifizieren, 2 Nummer setzen, 3 Helligkeit setzen, 4 Entkoppeln |
| 7 | 1 | Argument (Sekunden, Nummer oder Helligkeit) |

## Pairing (Netz 0, offener Schlüssel)

**Pair-Angebot** (Station an alle, alle 100 ms solange das Fenster offen ist):

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 2 | Netz-ID der Station |
| 2 | 1 | Funkkanal der Station |
| 3 | 16 | Schlüssel der Station |
| 19 | 12 | Stationsname, ASCII, mit Nullen aufgefüllt |

**Pair-Anfrage** (Empfänger an Station, alle 300 ms bis zur Bestätigung):

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 6 | MAC des Empfängers (muss zur Absenderadresse passen) |
| 6 | 2 | gewünschte Netz-ID |
| 8 | 1 | Nummer des Empfängers |
| 9 | 2 | Firmware-Version |

**Pair-Bestätigung** (Station an einen Empfänger):

| Offset | Länge | Feld |
| --- | --- | --- |
| 0 | 6 | MAC des Ziels |
| 6 | 2 | Netz-ID |

Ablauf: Der Empfänger hört jeden Kanal 250 ms ab (ein Durchlauf gut 3 s),
wählt das Angebot mit dem stärksten Signal, wechselt auf dessen Kanal und
fragt an. Erst mit der Bestätigung speichert er Netz-ID, Schlüssel und Kanal.
Kommt 3 s keine Bestätigung, sucht er neu; nach 60 s gibt er auf.

## Anzeige am Empfänger

| Lage | Vorne (Publikum) | Hinten (Kameramann) |
| --- | --- | --- |
| Program | rot | rot |
| Preview | aus (optional grün) | grün |
| aus | aus | aus |
| Funk länger als 2 s weg | aus | blau blinkend, 2 Hz |
| Bridge hat Mischer verloren | aus | gelb blinkend, 1 Hz |
| Identifizieren | weiß blinkend, 4 Hz | weiß blinkend, 4 Hz |
| Pairing, Suche | aus | weiß blinkend, 1 Hz |
| Gerade gekoppelt | weiß blinkend 2 s | weiß blinkend 2 s |

Vorne erscheint nie eine Warnung, damit das Publikum nicht irritiert wird und
nie ein veraltetes Rot leuchtet.
