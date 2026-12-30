# Drishti Lab Assistant

A talking voice assistant for an electronics / computer lab, built on a classic 30-pin ESP32.

Hold the button, speak in **Marathi, Hindi or English**, release - the device sends the audio
over WiFi to a small Python server on a laptop. The server asks Google Gemini for the answer,
converts it to speech, and the ESP32 plays it through the speaker while the OLED shows the
heard question and an answer caption.

![Drishti Lab Assistant device](docs/photos/device-front.jpg)

```
[ESP32 + INMP441 mic + MAX98357A amp + SSD1306 OLED]
        |  WiFi (same network): audio in, text header + PCM out
        v
[Laptop: local_assistant/server.py]  ->  Gemini (answer)  ->  edge-tts (Marathi/Hindi/English voice)
```

## Features

- Push-to-talk in **Marathi, Hindi, English** - answer spoken in the same language (3 neural voices)
- **Conversation memory** - follow-up questions ("give its truth table") use the last 3 turns
- **OLED UI** - Ready / Listening + level bar / Thinking / Heard text / answer caption
- **Button** - hold to talk (max 15 s, auto-stop on silence), press during playback to stop, press while thinking to cancel
- **WiFi setup portal** - on a new WiFi the device opens an access point `Drishti-Setup`; set WiFi from a phone, no reflash
- **Auto-discovery** - the device finds the laptop's IP over UDP; changing laptop IP needs no firmware change
- **Auto-start** - `install.cmd` makes the laptop server start on login (Windows)

## Hardware

| Part | Role | Pins |
|---|---|---|
| ESP32 DevKit V1, 30-pin (WROOM-32, 4 MB) | Brain + WiFi | - |
| SSD1306 OLED 0.96" (I2C, 0x3C) | Display | SDA 4, SCL 15 |
| INMP441 microphone (I2S) | Voice input | WS 25, SCK 26, SD 32, L/R -> GND |
| MAX98357A amplifier (I2S) | Speaker output | BCLK 14, LRC 27, DIN 33 |
| Speaker 4-8 ohm | Audio out | - |
| Push button (GPIO19) + onboard BOOT (GPIO0) | Push-to-talk | to GND |
| USB cable + 5 V supply | Power | - |

Full wiring sheet: [docs/wiring.html](docs/wiring.html)

## Repository structure

```
local_assistant/            laptop server (Python)
  server.py                 audio in -> Gemini -> TTS out (TCP 5000, UDP discovery 5001)
  requirements.txt          google-genai, edge-tts, miniaudio
  install.cmd               one-click laptop setup (deps, API key, firewall, autostart)
  start_server.cmd          start the server manually
  DELIVERY_GUIDE.md         client setup, usage and troubleshooting guide
  api_key.txt               Gemini API key (local only, git-ignored)
  lab_assistant/
    lab_assistant.ino       ESP32 firmware (Arduino ESP32 core 3.x)
docs/
  wiring.html               wiring sheet
  photos/                   device photos
  FORMATIVE ASSESSMENT(K3) EVALUATION SHEET - 11 WEEKS (WITH NAMES).docx
```

## Laptop server

1. Install Python 3.11 (https://www.python.org/downloads/, tick "Add python.exe to PATH").
2. Copy the project to the laptop, e.g. `C:\Drishti\local_assistant`.
3. Double-click `install.cmd` - installs packages, asks for the Gemini API key
   (create one at https://aistudio.google.com), opens the firewall and enables auto-start.
4. The laptop and the ESP32 must be on the **same WiFi**; the laptop needs **internet**
   (Gemini and edge-tts run online).

Manual start: `python server.py` (needs `api_key.txt` or the `GEMINI_API_KEY` env var).

## Device firmware

`local_assistant/lab_assistant/lab_assistant.ino` - Arduino ESP32 core 3.x with
Adafruit SSD1306, Adafruit GFX and WiFiManager libraries
(compile: `arduino-cli compile --fqbn esp32:esp32:esp32 lab_assistant`).

On first power-up on a new WiFi the device shows `WiFi setup / AP: Drishti-Setup`:
connect a phone to `Drishti-Setup`, open `192.168.4.1`, pick the WiFi and enter the password.
Then the device finds the laptop server automatically and shows `Ready`.

See [local_assistant/DELIVERY_GUIDE.md](local_assistant/DELIVERY_GUIDE.md) for the complete
client setup, daily usage and troubleshooting instructions.
