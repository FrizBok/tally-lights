# Inbetriebnahme Schritt für Schritt

Diese Anleitung führt vom ausgepackten Board bis zum ersten Tally. Was beim
ersten Mal geprüft werden soll, steht in der [Prüfliste](hardware-checklist.md).

## 1. Werkzeug

1. [VS Code](https://code.visualstudio.com/) mit der Erweiterung
   **PlatformIO IDE** installieren (oder die PlatformIO-CLI).
2. Dieses Repository klonen und in VS Code öffnen. PlatformIO lädt beim
   ersten Bauen alles Nötige selbst.

## 2. Bridge flashen

1. Olimex ESP32-POE-ISO-EA per USB anschließen, Antenne an die u.FL-Buchse.
   **Nicht gleichzeitig über PoE und USB versorgen**, außer beim ISO-Modell
   (das ist galvanisch getrennt und darf beides).
2. `pio run -e bridge -t upload`
3. `pio device monitor -e bridge` öffnen. Es erscheint `tally bridge 0.x`.
4. Netzwerkkabel ins Regienetz stecken, `status` eingeben: dort steht die
   IP-Adresse (mit Bedienteil auch auf dem Display). Beim ersten Start legt die
   Station ihr eigenes Funknetz an (`new station network ...`).

## 3. Quelle einstellen

Mit Bedienteil geht das am Gerät: Rad drücken → *Quelle* → Typ → IP-Adresse
(siehe [station.md](station.md)). Oder im Browser `http://<ip-der-bridge>/` öffnen, unter **Einstellungen**:

- **ATEM:** Quelle ATEM, IP des Mischers. Empfänger 1 bis n folgen
  standardmäßig Eingang 1 bis n auf der Haupt-M/E.
- **vMix:** Quelle vMix, IP des vMix-Rechners. In vMix muss nichts
  eingestellt werden (TCP-API auf Port 8099 ist immer aktiv).
- **OBS:** In OBS unter *Werkzeuge → WebSocket-Servereinstellungen* den
  Server aktivieren und das Passwort notieren. In der Bridge Quelle OBS,
  IP des OBS-Rechners und Passwort eintragen; pro Empfänger die Szene(n)
  angeben.

Nach **Speichern** zeigt die Kopfzeile grün „connected“.

## 4. Empfänger flashen und nummerieren

1. Empfänger nach [docs/receiver.md](receiver.md) verdrahten.
2. `pio run -e receiver -t upload`
3. Nummer vergeben (1 bis 16): Taster 1,5 s halten, mit kurzen Drücken
   hochzählen, wieder 1,5 s halten. Oder in der Weboberfläche in der
   Spalte „Nr.“. Alternativ in der Empfänger-Konsole `id 3`.
   Mehr als 16 Kameras: zweite Station am selben Mischer, ihre Empfänger
   zeigen 17 bis 32 (siehe [station.md](station.md)).
4. Koppeln: an der Station im Menü *Pairing starten* wählen (oder in der
   Weboberfläche *Pairing starten*), dann am Empfänger den Knopf halten,
   bis das Display „PAIRING“ zeigt (5 s), und loslassen.
   Er zeigt „GEKOPPELT“ und erscheint in der Weboberfläche unter
   **Empfänger**. Einmal pro Empfänger nötig, siehe [station.md](station.md).

## 5. Prüfen

- Am Mischer schneiden: Der Platz in **Live-Tally** und der Empfänger
  wechseln gleichzeitig auf Rot/Grün.
- Bridge ausschalten: Empfänger blinken nach 2 s hinten blau.
- Mischer-Kabel ziehen: Empfänger blinken hinten gelb.

## Mehrere Systeme

Jede Station hat ihr eigenes Netz mit eigenem Schlüssel; Empfänger hören nur
auf die Station, mit der sie gekoppelt sind. Zwei Systeme im selben Saal
brauchen also nichts weiter. Am besten liegen sie auf verschiedenen Kanälen
(1, 6, 11), das sucht jede Station beim ersten Start selbst aus.

Zwei Stationen am **selben** Mischer (gleiche Quelle und Adresse) arbeiten
dagegen zusammen: die zweite übernimmt die Kameras 17 bis 32, siehe
„Mehr als 16 Kameras“ in [station.md](station.md).
