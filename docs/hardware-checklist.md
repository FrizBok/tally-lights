# Prüfliste für den ersten Hardwaretest

Alles in dieser Liste lässt sich ohne echte Geräte nicht prüfen. Ergebnisse
bitte mit Datum, Firmware-Version und Gerätemodell hier eintragen.

## Quellen

- [ ] ATEM Mini: Verbindung, Tally bei Cut, Auto-Übergang und Keyer
- [ ] ATEM Constellation: Haupt-M/E, zweite M/E, Aux; Nummerierung der M/Es und Aux-Busse stimmt mit der Weboberfläche überein
- [ ] vMix: Tally über TCP 8099 (Version notieren)
- [ ] OBS: WebSocket v5 mit Passwort, Studio-Modus an und aus (Version notieren)
- [ ] Verhalten bei Neustart des Mischers und Kabel ziehen: Empfänger zeigen gelb, danach automatisch wieder Tally

## Funk

- [ ] Ethernet und ESP-NOW gleichzeitig auf der Bridge: kein Paketverlust im Regienetz, keine Verzögerung der Tally-Pakete
- [ ] Reichweite mit externer Antenne: 30 m und 50 m, freie Sicht und durch Personen
- [ ] Verlorene Pakete laut Statusanzeige unter 1 % bei 50 m
- [ ] Latenz Schnitt bis LED mit Logikanalysator (Ziel unter 20 ms, Grenze 50 ms)
- [ ] Zwei Stationen im selben Raum, auch auf demselben Kanal: jeder Empfänger zeigt nur das Tally seiner Station
- [ ] Pairing: Menü *Pairing starten*, Empfängerknopf 5 s, Empfänger nach unter 10 s gekoppelt; mit zwei offenen Stationen nimmt er die nähere
- [ ] Entkoppeln über Menü und Weboberfläche: Empfänger zeigt „KOPPELN“, verschwindet aus der Liste
- [ ] Empfänger findet den Kanal der Bridge nach Kanalwechsel selbst (unter 5 s)
- [ ] Long-Range-Modus von ESP-NOW im Vergleich messen, falls die Reichweite knapp ist
- [ ] 8 Empfänger gleichzeitig: alle in `receivers`, keine Statusmeldungen verloren

## Station

- [ ] Bedienplatine vor dem ersten Einschalten durchgepiept: kein Schluss 3,3 V–GND und 5 V–GND ([station-bau.md](station-bau.md))
- [ ] Bedienplatine gleitet in den Führungsnuten, Deckelrippe hält sie ohne Klappern
- [ ] Farbdisplay (ST7789) zeigt nach dem Start die Startseite, Tally 1–16 live in Rot/Grün
- [ ] Ein/Aus 2 s: Display dunkel, Ring glimmt schwach, Empfänger zeigen „kein Signal“; kurzer Druck weckt
- [ ] Drehrad: ein Klick = ein Eintrag in beide Richtungen (sonst `kEncoderTransitionsPerDetent`)
- [ ] Rad halten = zurück, kurzer Druck = Auswahl, kein Doppelauslösen
- [ ] BUT1 auf der Olimex startet/stoppt Pairing (Service)
- [ ] Quelle und Mischer-IP nur am Gerät einstellen, nach Neustart noch da
- [ ] LED-Ring: leuchtet verbunden, blinkt langsam bei Mischer weg, schnell beim Pairing; Helligkeit neben Monitoren ok (`kRingBrightness`)
- [ ] USB-C allein versorgt die Station (mit Switch ohne PoE)
- [ ] PoE und USB-C gleichzeitig: kein Neustart beim Ein-/Ausstecken, nichts wird warm
- [ ] Externe SMA-Antenne: Reichweite gegenüber der Klebeantenne

## Empfänger

- [ ] LED vorne bei Scheinwerferlicht sichtbar, Helligkeit einstellbar
- [ ] LED und Display hinten aus Sicht des Kameramanns gut ablesbar
- [ ] Akkulaufzeit bei typischer Helligkeit mindestens 12 h
- [ ] Betrieb und Laden gleichzeitig über USB-C
- [ ] Akkuanzeige stimmt (Spannung gegen Multimeter)
- [ ] Blau-Blinken spätestens 2 s nach Abschalten der Bridge
- [ ] Spannungsteiler: angezeigte Akkuspannung ±50 mV gegen Multimeter
- [ ] USB-Erkennung über „Zelle voll“ ist zu ungenau? Dann eigenen Sense-Pin vorsehen
- [ ] Taster in der Rückwand: Helligkeit, Nummernwahl (1,5 s), Aus (3 s) und Pairing (5 s) funktionieren mit Handschuhen; Display und Rück-LED zeigen beim Halten jeweils, was beim Loslassen passiert
- [ ] Aus und Ein: 3 s halten → AUS; 1 s halten → EIN; kurzer Stoß weckt nicht dauerhaft
- [ ] Variante A ausgeschaltet: Ruhestrom am Akku unter 1 mA (Boost-LED ausgelötet, Q1 schaltet die LEDs ab)
- [ ] Display bei Sonnenlicht ablesbar
- [ ] Nummernwahl per Taster: Nummer 1 bis 16 wählbar, bleibt nach Neustart, Bridge zeigt sie sofort
- [ ] Nummer aus der Weboberfläche („Ersetzt Nr. X“) bleibt nach Neustart
- [ ] Tausch im Betrieb: Empfänger ausschalten, Ersatzgerät ohne Nummer einschalten, in der Weboberfläche „Ersetzt Nr. X“; Ersatzgerät zeigt innerhalb 1 s das richtige Tally
- [ ] Nummer per Weboberfläche ändern kommt beim ersten Versuch an (Befehle sind unbestätigt, 3× gesendet)

## Empfänger Variante B (AA-Pack)

- [ ] Selbst gebautes 2 × AA-Pack liefert 5 V bei 300 mA bis die Zellen leer sind, ohne Abschalten
- [ ] Laufzeit je Zelltyp messen und `packtime`-Standard anpassen (Annahme: NiMH 5 h)
- [ ] Pufferzeit messen: Pack ziehen, Tally rot, Zeit bis LED aus und bis Neustart (Annahme 35 s / 100 s)
- [ ] Restzeit-Anzeige „PUFFER“ gegen Stoppuhr; Last-Annahmen 0,6 W / 0,4 W in `pack_power.h` korrigieren
- [ ] Packwechsel unter 10 s ohne Flackern und ohne Neustart
- [ ] WS2812 bei 3,8–4,8 V Versorgung mit 3,3-V-Datenleitung: keine Fehlfarben
- [ ] Einstecken bei leerem Kondensator: kein Spannungseinbruch am Pack, Lader begrenzt auf 150 mA
- [ ] Tiefschlaf unter 2,0 V und Wiederanlauf nach Einstecken
- [ ] ADC-Schwellen: USB 4,3 V und Kondensator 3,8 V / 2,0 V gegen Multimeter
