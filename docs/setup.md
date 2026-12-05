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
   IP-Adresse.

## 3. Quelle einstellen

Im Browser `http://<ip-der-bridge>/` öffnen, unter **Einstellungen**:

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
3. Nummer vergeben: Drehschalter auf die Kameranummer stellen (1 bis 16).
   Für 17 bis 40: Taster 1,5 s halten, mit kurzen Drücken hochzählen,
   wieder 1,5 s halten. Alternativ in der Empfänger-Konsole `id 3`.
4. Der Empfänger sucht den Funkkanal selbst und erscheint nach wenigen
   Sekunden in der Weboberfläche unter **Empfänger**.

## 5. Prüfen

- Am Mischer schneiden: Der Platz in **Live-Tally** und der Empfänger
  wechseln gleichzeitig auf Rot/Grün.
- Bridge ausschalten: Empfänger blinken nach 2 s hinten blau.
- Mischer-Kabel ziehen: Empfänger blinken hinten gelb.

## Mehrere Systeme

Laufen zwei Tally-Systeme im selben Saal, bekommt jedes eine andere
**Netz-ID** (Bridge: Einstellungen; Empfänger: Konsole `network 2`) und
möglichst einen anderen Funkkanal.
