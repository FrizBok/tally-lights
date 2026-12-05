# Empfänger: Aufbau und Bedienung

Diese Seite beschreibt Variante A mit eingebautem Akku (LiPo-Flachakku 3,7 V,
3000 mAh). Wie man ihn auf Lochraster baut und ins Gehäuse setzt, steht in
[bauanleitung-empfaenger.md](bauanleitung-empfaenger.md). Variante B
ohne Akku, versorgt aus einem AA-Wechselpack über USB-C, steht in
[receiver-usb.md](receiver-usb.md).

## Verdrahtung (Prototyp auf Seeed XIAO ESP32-S3)

| XIAO-Pin | GPIO | Anschluss |
| --- | --- | --- |
| D0 | 1 | Akkuspannung über Spannungsteiler 2 × 100 kΩ (Akku+ → 100k → D0 → 100k → GND) |
| D1 | 2 | Lichtleiste vorne (8 × WS2812B), Daten-Eingang über 330 Ω |
| D2 | 3 | LED hinten (WS2812B), Daten-Eingang über 330 Ω |
| D3 | 4 | Taster gegen GND (weckt auch aus dem Tiefschlaf) |
| D4 | 5 | OLED SDA |
| D5 | 6 | OLED SCL |
| D9 | 8 | nur A: LED-Abschaltung, über 100 kΩ an die Basis des BC547, der das Gate des AO3401 nach GND zieht |
| 5V | – | 5-V-Ausgang des Mini-Boosts hinter der TP4056-Ladeplatine (XIAO direkt, LEDs über den AO3401) |
| GND | – | gemeinsame Masse |

D6, D7 und D10 sind frei.

Die Antenne kommt an die u.FL-Buchse des XIAO. Die Pinbelegung steht auch in
`src/receiver/pins.h`; die Zahl der LEDs vorne (8) wird dort eingestellt. Das
OLED ist um 180° gedreht eingebaut (Pins unten), die Firmware dreht das Bild.

## Anzeige

| Lage | Vorne | Hinten (LED) | Display |
| --- | --- | --- | --- |
| Program | rot | rot | Nummer, „PGM“ |
| Preview | aus (per `preview on` grün) | grün | Nummer, „PVW“ |
| aus | aus | aus | Nummer |
| kein Funk seit 2 s | aus | blau blinkend | „KEIN FUNK“ |
| Bridge ohne Mischer | aus | gelb blinkend | „MISCHER?“ |
| Identifizieren | weiß blinkend | weiß blinkend | – |

Unten im Display stehen Akkustand und Empfangsstärke.

## Bedienung am Gerät

Es gibt nur einen Taster; er sitzt versenkt in der Rückwand. Er wirkt beim
**Loslassen**, und wie lange man gehalten hat, entscheidet, was passiert.
Ab 0,7 s zeigt das Display groß, was beim Loslassen passiert, darunter
einen Balken bis zum nächsten Schritt; die LED hinten zeigt es in Farbe:

| Halten | Display | LED hinten | beim Loslassen |
| --- | --- | --- | --- |
| kurz (unter 0,7 s) | – | – | Helligkeit vorne wechseln (niedrig, mittel, hoch) |
| 0,7–1,5 s | NICHTS | aus | nichts |
| ab 1,5 s | NUMMER | weiß | Nummernwahl |
| ab 3 s | AUS | rot | ausschalten |
| ab 5 s | PAIRING | blau | Station suchen und koppeln |
| ab 8 s | NICHTS | aus | nichts (zum Abbrechen einfach weiter halten) |

- **Nummer wählen:** Die Nummer blinkt; kurz drücken zählt hoch (nach 16
  wieder 1), 1,5 s halten speichert (Display „SPEICHERN“). Ohne Eingabe
  bricht die Auswahl nach 10 s ab. Die neue Nummer wird sofort an die
  Bridge gemeldet. Alternativ setzt man die Nummer in der Weboberfläche
  (Spalte „Nr.“); es gilt immer die letzte Änderung, auch nach Aus- und
  Einschalten.
- **Kameras 17 bis 48:** Der Empfänger zählt immer 1 bis 16 an seiner
  Station. Ist er an eine zweite Station am selben Mischer gekoppelt (Bank 2),
  zeigt er 16 mehr an: Nummer 3 = Kamera 19.
- **Ausschalten:** Display zeigt kurz „AUS“, dann ist alles dunkel. Der
  Empfänger schläft (Variante A zieht dann unter 1 mA, siehe
  Bauanleitung). **Einschalten:** Taster 1 s halten, das Display zeigt
  „EIN“, hinten leuchtet es grün; loslassen, er startet. Ein kurzer Stoß in
  der Tasche schaltet ihn also nicht ein. Auch per Konsole: `off`.
- Während der Station-Suche (Pairing) bricht jedes Loslassen die Suche ab,
  außer nach 3 s (aus) und 5 s (Suche neu starten).

## Funkkanal

Der Empfänger sucht den Kanal der Bridge selbst: Hört er 3 s nichts, prüft
er die Kanäle 1 bis 13 nacheinander und bleibt auf dem ersten, auf dem
Pakete seiner Station ankommen. Den Kanal merkt er sich für den nächsten
Start.

## Pairing

Ein neuer Empfänger gehört zu keiner Station und zeigt „KOPPELN“. An der
Station im Menü *Pairing starten* wählen, dann am Empfänger den Knopf **5 s halten**.
Ablauf und Anzeigen in [station.md](station.md#pairing).

## Serielle Konsole (115200 Baud)

```
info              Firmware, MAC, Nummer, Netz, Kanal, Paketstatistik
pair              Pairing starten (wie Knopf 5 s halten)
off               ausschalten (Tiefschlaf, Einschalten mit Taster 1 s)
unpair            Station vergessen
id 5              Nummer setzen (0 = keine)
network 1         Netz-ID von Hand (normalerweise per Pairing)
key <32 hex>      Schlüssel von Hand (Bridge: `show` zeigt ihn)
preview on|off    vorne auch Preview (grün) zeigen
power battery|pack  Variante A (Akku) oder B (AA-Pack, siehe receiver-usb.md)
packtime 300      Variante B: erwartete Pack-Laufzeit in Minuten
```

Für den WLAN-Modus (siehe unten):

```
mode espnow|wifi  Betriebsart; ein Wechsel startet den Empfänger neu
wifi ssid <Name>  WLAN-Name (Leerzeichen erlaubt)
wifi pass <Text>  WLAN-Passwort, 8–63 Zeichen; `-` = offenes Netz. Wird nie angezeigt
wifi ip dhcp      Adresse per DHCP (Standard)
wifi ip 10.77.0.21 255.255.255.0 10.77.0.1   feste Adresse, Maske, Gateway
wifi power adaptive|full|save   Stromsparen (Standard adaptive)
wifi scan         WLANs in Reichweite auflisten
hub 10.77.0.1     Adresse des PC-Hubs (optional, sonst sucht der Empfänger ihn)
hub auto          Hub-Adresse vergessen
restart           neu starten (im WLAN-Modus gelten geänderte WLAN-Einstellungen erst danach)
```

## WLAN-Modus (PC als Hub)

Statt über ESP-NOW von einer Station kann ein Empfänger sein Tally über ein
normales WLAN vom PC-Hub bekommen (Windows-Programm, eigener PR). Gedacht ist
ein eigenes WLAN bzw. VLAN nur für Tallys und PC: 2,4 GHz, 20 MHz, Kanal fest,
DTIM 1. Der PC hängt per Kabel in diesem Netz und hat dort eine feste Adresse.

Einrichten per USB (bei A vorher den Akku abstecken, USB-C des XIAO am Laptop), in der
Einrichtungsseite des Hubs oder in jeder seriellen Konsole:

```
wifi ssid Tally
wifi pass geheimes-passwort
network 4711                        Netz-ID des Hubs
key 0102030405060708090A0B0C0D0E0F10  Schlüssel des Hubs
hub 10.77.0.1                       optional
mode wifi                           speichert und startet neu
```

Zurück zur Station: `mode espnow` (Netz-ID und Schlüssel dann neu per
Pairing). Pairing per Knopf (5 s halten) geht auch im WLAN-Modus, wenn im
Hub das Pairing offen ist.

Der Hub schickt jedem Empfänger sein Tally-Paket einzeln (UDP-Unicast,
Port 7468), im selben Takt wie die Station. Der Empfänger antwortet mit
seinem Status an den Hub; die Adresse des Hubs lernt er aus dem ersten
gültig signierten Tally-Paket. Solange er den Hub nicht kennt oder 5 s nichts
von ihm hört, schickt er seinen Status zusätzlich als Broadcast, damit ein
neu gestarteter Hub ihn sofort wiederfindet. Eine feste Adresse am Empfänger
ist nicht nötig.

Anzeige: ohne WLAN-Verbindung „KEIN WLAN“, mit WLAN aber ohne Hub „KEIN HUB“;
vorne bleibt es dann dunkel, hinten blinkt es blau wie bei Funkverlust.

**Stromsparen** (`wifi power`):

| Einstellung | Verhalten | Verzögerung | Laufzeit A (mittel) |
| --- | --- | --- | --- |
| `adaptive` | Funk ständig an, solange die eigene Kamera auf Preview oder Program ist, die Verbindung fehlt oder gekoppelt wird; sonst Modem-Sleep | aus → Program bis etwa 100 ms, sonst 3–10 ms | etwa 17 h |
| `full` | Funk immer an | 3–10 ms | etwa 13 h |
| `save` | immer Modem-Sleep | bis etwa 100 ms bei DTIM 1 | etwa 23 h |

Laufzeiten gerechnet, nicht gemessen (Konzeptdokument WLAN-Modus). Die
Weboberfläche zeigt pro Empfänger die gemessene Laufzeit eines Tally-Pakets
hin und zurück.

## Von der Bridge aus

In der Bridge-Konsole:

```
receivers                           alle gehörten Empfänger mit Akku und Signal
identify 5                          Empfänger mit Nummer 5 blinkt 5 s weiß
renumber 5 7                        Empfänger mit Nummer 5 bekommt Nummer 7
renumber 24:6F:28:AA:00:05 7        Gerät mit dieser MAC bekommt Nummer 7 (0 = keine)
replace 4 24:6F:28:AA:00:05         Gerät übernimmt Nummer 4, ein noch aktives
                                    altes Gerät mit Nummer 4 verliert seine Nummer
brightness 5 200                    Helligkeit vorne setzen (0-255)
unpair 5                            Empfänger vergisst diese Station
pair / pair stop                    Pairing-Fenster öffnen (60 s) / schließen
```

Statt der Nummer geht bei `identify`, `renumber` und `brightness` auch die
MAC-Adresse. Zwei Empfänger mit derselben Nummer werden in `receivers` als
„DUPLICATE NUMBER“ markiert.

## Tally im Betrieb tauschen

Fällt ein Empfänger aus (Akku leer, defekt), ein Ersatzgerät einschalten.
Ist es noch nicht mit dieser Station gekoppelt, zuerst koppeln (Menü *Pairing starten*,
Empfängerknopf 5 s). Den Funkkanal findet es selbst. Dann eine der drei Wege:

- **Weboberfläche:** Ein Ersatzgerät ohne Nummer erscheint oben unter
  **Empfänger** als „Neues Gerät ohne Nummer“ mit Knöpfen „Ersetzt Nr. X“
  für jede Nummer, für die gerade kein Gerät online ist (die Nummer des
  gerade ausgefallenen Geräts steht vorne). Ein Klick, und das Ersatzgerät
  zeigt sofort das Tally dieser Kamera. Ist das alte Gerät noch an, verliert
  es seine Nummer. Jede Nummer lässt sich außerdem direkt in der Spalte
  „Nr.“ ändern; doppelte Nummern werden rot markiert.
- **Am Gerät:** Taste 1,5 s halten, Nummer wählen (1 bis 16), 1,5 s
  halten.
- **Bridge-Konsole:** `replace 4 <mac>`.

Ein Ersatzgerät, das schon eine Nummer hat, zeigt einfach dieses Tally;
dann in der Spalte „Nr.“ umstellen.

## Strombedarf

Das Ziel von 12 h mit einer 3000-mAh-Zelle erlaubt im Schnitt etwa 250 mA.
Der ESP32 braucht mit ständig aktivem Empfang rund 100 mA. Die Lichtleiste
(8 LEDs) in Rot braucht bei voller Helligkeit grob 8 × 20 mA = 160 mA, bei
mittlerer Stufe (96/255) etwa 60 mA, solange die Kamera auf Sendung ist. Das ist eine Schätzung; der
echte Verbrauch wird beim Hardwaretest gemessen.
