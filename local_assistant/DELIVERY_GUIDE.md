# Drishti Lab Assistant - Setup & Delivery Guide

Voice assistant device for an electronics / computer lab.
Ask a question in **Marathi, Hindi or English** - the device answers by voice in the same language,
and shows the heard question + answer summary on the OLED screen.

```
[ESP32 + mic + speaker + OLED]  <-- WiFi (same network) -->  [Laptop: server.py -> Gemini + TTS]
```

The device needs **internet** (answers are generated online) and must be on the **same WiFi**
as the laptop running the server.

---

## What you need

- Drishti device (ESP32 box) with USB power
- Laptop (Windows) on the lab WiFi
- A Gemini API key from https://aistudio.google.com (client's own Google account)
- The `Drishti` folder copied to the laptop (e.g. `C:\Drishti`)

---

## 1. Laptop setup (one time, ~5 minutes)

1. Copy the `Drishti` folder (contains `server.py`, `requirements.txt`, `start_server.cmd`,
   `install.cmd`, this guide) to `C:\Drishti`.
2. If Python is not installed: install **Python 3.11** from https://www.python.org/downloads/
   and tick **"Add python.exe to PATH"** during install.
3. Double-click **`install.cmd`** (it asks for admin rights, click Yes).
   It does everything:
   - installs packages (`google-genai`, `edge-tts`, `miniaudio`)
   - asks for the **Gemini API key** (paste it once) and saves it to `api_key.txt`
   - opens Windows Firewall for the device (TCP 5000, UDP 5001)
   - adds the server to auto-start (runs on every login)
   - starts the server immediately and confirms port 5000 is listening
4. Connect the laptop to the **same WiFi router** the device will use.

After this, the server starts by itself whenever the laptop logs in.
Manual start any time: double-click `start_server.cmd`.
Logs: `server_run.log` in the same folder.

---

## 2. Device WiFi setup (one time per WiFi network)

No reflashing needed - the device has its own WiFi setup page.

1. Power on the device (USB). It tries known WiFi for ~15 seconds.
2. OLED shows **`WiFi setup` / `AP: Drishti-Setup`** when it cannot connect.
3. On a phone: connect WiFi to **`Drishti-Setup`** (no password).
4. Phone browser opens `192.168.4.1` automatically (else type it).
5. Choose the lab WiFi, enter its password, press **Save**.
6. Device connects, finds the laptop automatically ("Finding..." -> "Server found"),
   and shows **`Ready` / `Hold button + speak`**.

The device remembers this WiFi and the laptop address. If the laptop's IP changes
(WiFi reconnect), the device finds it again by itself.

---

## 3. Using the device

| Action | How |
|---|---|
| Ask a question | **Hold** the button, speak, **release** |
| Stop the answer / cancel | Press the button while it is thinking or playing |
| Follow-up question | Just ask - it remembers the last 3 questions |

OLED states:

- **Ready / Hold button + speak** - idle
- **Listening + bar** - recording (max 15 s, or stops early after 1.5 s silence)
- **Thinking / Wait...** - asking the AI
- **Heard: ...** then answer caption - what it heard and the answer summary
- **No server / Check laptop + firewall** - laptop server not reachable (same WiFi? server running?)
- **WiFi setup / AP: Drishti-Setup** - connect it to WiFi (section 2)
- **No response / Server timeout** - internet or API key problem on the laptop

---

## 4. Troubleshooting

| Problem | Check |
|---|---|
| `No server` | Laptop on? Same WiFi as device? Server running (`start_server.cmd`)? |
| `WiFi setup` appears | Normal on a new WiFi - do section 2 from a phone |
| "Error - check laptop" on screen | Laptop has no internet, or `api_key.txt` is missing/wrong |
| Takes long / no reply | Slow internet. It retries automatically, max ~30 s. Press button to cancel |
| No sound | Check USB power and speaker wiring |
| Server not starting | Run `start_server.cmd`, read `server_err.log` |

---

## 5. Notes

- The server must be running on the laptop while the device is used; auto-start handles this after login.
- `api_key.txt` is personal - do not share or publish it.
- The device records only while the button is held.
- Firmware source (for reference / reflashing): `lab_assistant/lab_assistant.ino`
  (Arduino ESP32 core 3.x + Adafruit SSD1306, Adafruit GFX, WiFiManager libraries).
