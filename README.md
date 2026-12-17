# Aura OS 5 — SKJES3C28P

Experimenteller KI-Sprachassistent für das ESP32-S3-Touchdisplay (16 MB Flash / 8 MB PSRAM). Material-3-inspirierte UI, deutsche Sprachsteuerung, WLAN-Musik, BLE, Wetter und lokales Hosting KI-generierter HTML-Webseiten. Eine microSD ist optional.

## Fertige Firmware und Webflasher

Öffne [GitHub Actions](https://github.com/enti14/AuraOS/actions/workflows/build.yml), wähle einen erfolgreichen Lauf und lade das Artefakt **AuraOS-ESP32-S3** herunter. Es enthält:

- `AuraOS-merged.bin` (komplettes Flash-Image ab Adresse 0x0)
- `AuraOS-Webflasher.html` (einzelne HTML-Datei mit eingebetteter Firmware)
- Bootloader, Partitionstabelle und Firmware als einzelne BINs
- SHA-256-Prüfsummen und gerenderte UI-Vorschauen

ZIP entpacken, HTML in Chrome oder Edge öffnen und ESP32 per USB-Datenkabel verbinden. Internet ist für die Flash-Bibliothek nötig. Board und Flash-Größe vor Installation prüfen; bestehende Daten sichern. Falls kein serieller Port erscheint: BOOT halten, RESET drücken, BOOT loslassen.

## Funktionen

- OpenRouter, Google Gemini und Groq als Chat-Anbieter mit frei konfigurierbarer Modell-ID.
- Deutsche STT/TTS per konfigurierbarer Sprach-API; 44 typisierte KI-Geräteaktionen.
- Lautstärke, Helligkeit, LED, Rotation, Bluetooth, Wetterstadt, Navigation und Musik per Sprache.
- MP3/WAV über WLAN, MP3 über optionale microSD; Spotify über die Linux-Bridge im LAN, nicht nativ per Spotify Connect.
- ILI9341-Display, FT6336-Touch, ES8311-Audio, RGB-LED, lokale Webkonfiguration und QR-Code für generierte Websites.

## Erste Einrichtung

1. Setup öffnen, mit dem angezeigten WLAN Aura-Setup und seinem zufälligen Passwort verbinden.
2. WLAN-/QR-Menü öffnen und privaten Konfigurations-QR-Code scannen.
3. Heim-WLAN (2,4 GHz) und eigene API-Schlüssel sowie gültige Modell-IDs eintragen. Schlüssel nicht in GitHub oder öffentlichen Chats teilen.
4. Zum Sprechen Mikrofontaste oder BOOT im laufenden Betrieb kurz drücken. Hey Aura nur mit Einverständnis aller Personen im Raum am Gerät aktivieren.

Die Wakeword-Erkennung ist cloudbasiert und standardmäßig aus: Bei aktivierter Funktion werden erkannte Sprachabschnitte zur Transkription an den Sprach-Anbieter übertragen. Keine Offline-Wakeword-Erkennung; während Musik läuft, ist für Sprachsteuerung ein Tastendruck nötig. API-Kosten sind möglich. Lokales Webpanel verwendet HTTP, daher nur in einem vertrauenswürdigen privaten Netz betreiben; kein Port-Forwarding.

## Build unter Linux

```bash
sudo apt install fonts-dejavu-core ca-certificates
python3 -m pip install platformio==6.1.18 pillow qrcode
python3 tools/make_fonts.py
python3 tools/make_roots.py
python3 tools/check_control.py
python3 tools/preview.py
pio run -e es3c28p
pio run -e es3c28p -t upload
```

Die großen generierten Header `src/ui_fonts.h` und `src/roots.h` sowie die PNG-Vorschauen werden automatisch beim CI-Build erzeugt. Die TLS-Roots werden anhand der ursprünglichen SHA-256-Fingerabdrücke aus dem System-Truststore ausgewählt; dort fehlende Roots werden nicht wieder eingeführt. Schriftlizenz: `docs/FONT-LICENSE.txt`. Für macOS/Windows können die durch den Linux-Build erzeugten Dateien und der Webflasher verwendet werden.

## Hardware

| Funktion | Anschluss |
|---|---|
| ILI9341 | CS10, DC46, SCK12, MOSI11, MISO13, BL45 |
| FT6336 | SDA16, SCL15, Reset18, I2C 0x38 |
| ES8311 | I2C 0x18, MCK4, BCK5, DIN6, WS7, DOUT8 |
| Lautsprecher-Verstärker | GPIO1, aktiv LOW |
| RGB-LED | GPIO42 |
| BOOT | GPIO0 |
| microSD optional | CLK38, CMD40, D0 39 |

Hardware-Revision vor Flashen prüfen. Die Firmware ist experimentell; CI-Kompilierung ersetzt keinen Test auf physischer Hardware.

## Spotify-Bridge

Auf einem Linux-PC mit PipeWire/PulseAudio und Spotify:
```bash
python3 companion/aura_bridge.py --bind <private-LAN-IP>
```
Benötigt pactl, parec und playerctl. Den neuen Aura-Audioausgang für Spotify auswählen und Bridge-Adresse sowie ausgegebenen Schlüssel im privaten Webpanel speichern.
