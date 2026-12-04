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
- [ ] Zwei Systeme mit unterschiedlicher Netz-ID stören sich nicht

## Empfänger

- [ ] LED vorne bei Scheinwerferlicht sichtbar, Helligkeit einstellbar
- [ ] LED und Display hinten aus Sicht des Kameramanns gut ablesbar
- [ ] Akkulaufzeit bei typischer Helligkeit mindestens 12 h
- [ ] Betrieb und Laden gleichzeitig über USB-C
- [ ] Akkuanzeige stimmt (Spannung gegen Multimeter)
- [ ] Blau-Blinken spätestens 2 s nach Abschalten der Bridge
