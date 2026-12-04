# Simulatoren

Für jede Quelle gibt es einen kleinen Python-Simulator, der Schnitte abspielt.
Damit lässt sich die Bridge ohne echten Mischer testen: auf dem PC mit
`host_bridge` oder später mit der echten Bridge im selben Netz.

| Simulator | Port | Verhalten |
| --- | --- | --- |
| `tools/sim/atem_sim.py` | UDP 9910 | ATEM-Handshake, Bestätigungen, Wiederholungen, 2 M/Es, 2 Aux; M/E 1 schneidet durch die Kameras, Aux 1 folgt M/E 2 |
| `tools/sim/vmix_sim.py` | TCP 8099 | `SUBSCRIBE TALLY`, sendet `TALLY OK` bei jedem Schnitt |
| `tools/sim/obs_sim.py` | TCP 4455 | obs-websocket v5 mit optionalem Passwort, Studio-Modus, Szenen „Cam 1“ bis „Cam N“ |

Gemeinsame Optionen: `--port`, `--cameras` (Standard 4), `--interval`
Sekunden zwischen Schnitten (Standard 2). Der ATEM-Simulator kann mit
`--drop 0.2` zufällig 20 % der Pakete verwerfen, um Wiederholungen zu testen.

## Auf dem PC

```sh
pip install websockets pytest
cmake -B build && cmake --build build

python3 tools/sim/atem_sim.py &
build/host_bridge atem 127.0.0.1
```

`host_bridge` gibt bei jeder Änderung eine JSON-Zeile aus, z. B.

```
{"connected":true,"program":[2],"preview":[3],"me":[[2,3],[3,4]],"aux":[3,3010],...}
```

`host_bridge` funktioniert genauso gegen einen echten Mischer, z. B.
`build/host_bridge atem 192.168.10.240`. So lässt sich die Protokoll-Logik am
echten Gerät prüfen, bevor die Bridge-Hardware da ist.

## Automatische Tests

`pytest tools/sim` startet jeden Simulator gegen `host_bridge` und prüft,
dass jeder Schnitt in der richtigen Reihenfolge ankommt, beim ATEM auch mit
25 % Paketverlust, und dass OBS mit falschem Passwort nie als verbunden gilt.
Die CI führt diese Tests bei jedem Push aus.

## Grenzen

Die Simulatoren sind nach der Protokoll-Dokumentation und den Testdaten von
[sofie-atem-connection](https://github.com/Sofie-Automation/sofie-atem-connection)
gebaut, nicht von echten Geräten mitgeschnitten. Was sie bestätigen, muss am
echten Gerät noch einmal geprüft werden (siehe
[Prüfliste](hardware-checklist.md)).
