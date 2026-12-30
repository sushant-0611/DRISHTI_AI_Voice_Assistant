# Drishti Lab Assistant

A talking AI assistant on a classic 30-pin ESP32, running the XiaoZhi (xiaozhi.me) firmware.

Press the BOOT button, speak, and the device records your voice, sends it to the XiaoZhi cloud
(speech-to-text -> LLM -> text-to-speech), and plays the answer through the speaker. The OLED shows
the device state. Persona, language and voice are configured on your agent page at
https://xiaozhi.me/console/agents.

No ESP-IDF install is needed for the normal path: the official XiaoZhi online builder compiles the
firmware for this exact board and flashes it from Chrome/Edge.

![Drishti Lab Assistant front panel - OLED, speaker, INMP441 microphone and wake button](docs/photos/device-front.jpg)

---

## 1. Parts

| Part | Role |
|---|---|
| ESP32 DevKit V1, 30-pin (WROOM-32, 4 MB flash, no PSRAM) | Brain + Wi-Fi |
| SSD1306 OLED 0.96" (I2C, 128x64, address 0x3C) | Status display |
| INMP441 microphone (I2S, input) | Captures your voice |
| MAX98357A amplifier (I2S, output) | Drives the speaker |
| Speaker, 4-8 ohm, ~3 W | Audio out |
| Momentary push button | External wake / sleep toggle wired to GPIO19 (the onboard BOOT button also works) |
| Breadboard + jumper wires | Assembly |
| USB data cable + 5 V USB supply | Power and flashing |

The firmware target `bread-compact-esp32` in the XiaoZhi repository uses exactly this hardware set,
so all pin numbers below are the firmware defaults.

---

## 2. Wiring

All connections are for the classic ESP32 (30-pin). Match pins by the printed GPIO label, not by
physical position - clones order their headers differently.

### INMP441 microphone

| INMP441 pin | Connect to | Note |
|---|---|---|
| VDD | 3V3 | 3.3 V only - never 5 V |
| GND | GND | |
| L/R | GND | Selects the left channel |
| WS | GPIO25 | Word select / LRCK |
| SCK | GPIO26 | Bit clock |
| SD | GPIO32 | Mic data into ESP32 |

### MAX98357A amplifier + speaker

| MAX98357A pin | Connect to | Note |
|---|---|---|
| VIN | 5V / VIN | 5 V gives full volume |
| GND | GND | |
| LRC | GPIO27 | Left/right clock |
| BCLK | GPIO14 | Bit clock |
| DIN | GPIO33 | Audio data from ESP32 |
| SD | 3V3 | Enable + left channel; must NOT float or be low |
| GAIN | leave unconnected | Default 9 dB gain |
| Speaker + / - | Speaker terminals | Never connect a speaker terminal to GND |

### SSD1306 OLED

| OLED pin | Connect to |
|---|---|
| VCC | 3V3 |
| GND | GND |
| SDA | GPIO4 |
| SCL | GPIO15 |

Most 0.96" modules have onboard pull-ups; no extra resistors needed.

### Push button (wake / sleep)

Wire a momentary push button between **GPIO19** and **GND**. The stock firmware already registers
GPIO19 as its "ASR button": one click wakes the assistant when idle and stops the conversation when
it is listening; while it is replying, one click stops the reply. No resistor is needed - the
firmware enables the internal pull-up and the button is active-low.

| Button leg | Connect to |
|---|---|
| 1 | GPIO19 |
| 2 | GND |

The onboard **BOOT** button (GPIO0) keeps its own role: the same toggle, plus Wi-Fi provisioning
(short press during startup). The 30-pin headers do not expose GPIO0, so keep the external button on
GPIO19 - do not try to move it to GPIO0. If you want the external button to trigger provisioning
too, solder it in parallel with the onboard BOOT switch instead.

Do not hold BOOT while powering up - GPIO0 low at boot puts the ESP32 into download mode.
GPIO19 is not a strapping pin, so it is safe to press at any time.

### Power rules

- 5 V goes only to MAX98357A `VIN`. The mic and OLED are 3.3 V parts.
- Connect every GND to one common rail (star ground).
- Use a good USB port/cable. If the amp cuts out at high volume, use an 8 ohm speaker or a separate
  5 V supply with GND tied to the ESP32 GND.
- Power off / unplug USB before changing any wiring.

Pins to avoid: GPIO6-GPIO11 (internal flash) and GPIO34-GPIO39 (input only).

A printable visual reference is in [docs/wiring.html](docs/wiring.html) - open it in a browser.

---

## 3. Flash the firmware (online builder, no ESP-IDF)

Use desktop Chrome or Edge (Web Serial). Phones, Safari and Firefox will not work for web flashing.

1. Sign in at https://xiaozhi.me/console/ and open **Firmware builder**, or go directly to
   https://xiaozhi.me/console/firmware-builder and create a build.
2. Choose the settings:
   - Target chip: **ESP32**
   - Board: the classic-ESP32 breadboard entry, board ID **`bread-compact-esp32`**
     (do not pick `bread-compact-wifi` - that is the C3/S3 board)
   - Display: **SSD1306 128x64** (pick 128x32 only if your OLED is the short 0.96" variant)
   - Memory / flash: 4 MB, no PSRAM
   - Firmware language: **English**
   - Wake word: **off / none** (on-device wake models need PSRAM; use the button instead)
3. Start the build and wait for it to finish. Keep the build details (version + commit).
4. Click **Flash** on the finished task.
5. Put the board in download mode: hold **BOOT**, tap **EN/RST** once, release **BOOT**.
6. In the browser port dialog select the new COM port and connect. Wait until it reports success,
   then press **EN/RST** (or replug USB).
7. Optional: use **Download** to save the merged image. Offline flashing helper:
   `tools/flash-merged.bat COM5 merged-binary.bin` (read the comments first).

Flashing keeps your previous Wi-Fi settings when the partition layout is unchanged.

---

## 4. First boot: Wi-Fi and device binding

Network connection and account binding are two separate steps.

1. On first boot the OLED shows that provisioning mode is active and a hotspot name starting with
   `Xiaozhi`.
2. On your phone, connect to that hotspot. If the phone says "no internet", stay connected.
3. Open http://192.168.4.1 in the phone browser (the provisioning page is on the device itself).
4. Select your **2.4 GHz** Wi-Fi (or a 2.4 GHz phone hotspot), enter the password, save.
   The device restarts and joins the network.
5. When it is online it shows a **6-digit device code** on the OLED. If not, press the BOOT button
   once.
6. On https://xiaozhi.me/console/ open your agent (or create one named **Drishti Lab Assistant**),
   choose **Add device**, and enter the 6-digit code.
7. After binding, press BOOT once and the assistant should greet you through the speaker.

In the agent settings set language English, pick a voice, and describe the persona
(e.g. "You are Drishti, a helpful lab assistant...").

---

## 5. Daily use

| Action | Result |
|---|---|
| Short press external button (GPIO19), idle | Wake - starts listening (conversation on) |
| Short press external button (GPIO19), listening | Sleep - stops the conversation |
| Short press external button (GPIO19), speaking | Stops the current reply |
| Short press BOOT (GPIO0) | Same toggle as the external button |
| Short press BOOT during startup after a reset | Re-open Wi-Fi provisioning |
| Hold BOOT while powering on | Download mode - only for flashing |

The OLED shows network, listening and speaking states plus simple expressions.

---

## 6. Bring-up checklist

Test in this order; stop at the first failure and use the troubleshooting table.

1. Web flash reports success and the device restarts.
2. OLED lights up (blank screen = check SDA/SCL and 3.3 V).
3. `Xiaozhi-...` hotspot appears on your phone.
4. After entering Wi-Fi, the 6-digit code appears.
5. Console binds the device.
6. Press the external button (GPIO19) once - the assistant wakes (state changes on the OLED).
7. Say "Hello, what is two plus two?" - you hear a spoken answer.
8. Press the external button again - listening / the reply stops.
9. Press BOOT once - it behaves the same as the external button.

---

## 7. Troubleshooting

| Symptom | What to check |
|---|---|
| No COM port in browser | Use a data USB cable, install CP210x/CH340 driver, try another port, close other serial monitors |
| Port appears but flashing fails | Enter download mode again (hold BOOT, tap EN, release BOOT); unplug mic/amp/OLED signal wires temporarily (a peripheral on a strapping pin can block the flash), then reconnect one at a time |
| OLED stays blank | SDA=GPIO4, SCL=GPIO15, 3.3 V and GND; correct 128x64 / 128x32 selection; some modules label VCC/GND in a different order |
| No mic input (device hears nothing) | L/R tied to GND, SD=GPIO32, WS=GPIO25, SCK=GPIO26; check solder joints |
| No sound | MAX98357A SD pin to 3.3 V, DIN=GPIO33, BCLK=GPIO14, LRC=GPIO27, speaker on the +/- terminals, VIN on 5 V; raise volume/voice in console |
| Crackle or amp cuts out | Power supply sag - use 8 ohm speaker or separate 5 V with common GND, shorter wires |
| Device reboots in a loop | Brownout from amp peaks - better USB supply; check for shorts |
| OLED stays on "Wi-Fi Config / 192.168.4.1 hotspot" screen after Wi-Fi | Wi-Fi did not connect within 60 s of boot (hotspot off / out of range / 5 GHz only), so the firmware fell back to the provisioning access point and waits there until reset. Press EN/RST or power-cycle without touching BOOT with the 2.4 GHz hotspot on and nearby; or connect to the `Xiaozhi-XXXX` hotspot and re-enter the credentials |
| Wi-Fi fails | 2.4 GHz only, not a captive-portal/guest network; phone hotspot must be 2.4 GHz ("Maximize Compatibility" on iPhone) |
| Wi-Fi connects but no 6-digit code | Check internet access and device time; press BOOT once; reboot |
| Code rejected / expired | Use the code currently on the OLED, not an old photo |
| Device says bound to another account | Unbind it in the console, or follow the ownership request in XiaoZhi FAQ - do not keep reflashing |
| External button seems dead | Press once after the OLED shows idle - presses during connecting/listening hold are ignored or close the channel, so back-to-back presses look like nothing. If a tap still does nothing, the button is likely shorted: 4-leg tactiles connect legs 1-2 and 3-4 internally, so use diagonal legs (1-3 or 2-4). Verify with the raw sketch in `tools/gpio_test`: with the button removed, GPIO19 must read 1; a constant 0 means a permanent short, not a dead pin |

---

## 8. Optional: build the firmware from source

Only needed to change pins, board naming, or code. See [firmware/README.md](firmware/README.md).
The firmware source is https://github.com/78/xiaozhi-esp32 (ESP-IDF v6.0.1+, `release/v6.1`
recommended).

---

## 9. Client handover and re-provisioning

Wi-Fi credentials are **not** part of the firmware. They live in the NVS partition (offset
`0x9000`, 16 KB) and are written by the setup portal. Two consequences:

- Flashing `merged-binary.bin` from `0x0` overwrites NVS, so flash **first**, provision **last**.
- OTA updates from the console only replace the app partition, so credentials and the binding
  survive normal firmware updates.

Delivering a device:

1. Flash the merged image, boot it once, and confirm the OLED shows the `Xiaozhi-XXXX` hotspot.
2. Join that hotspot from a phone, open `http://192.168.4.1`, enter the client's 2.4 GHz SSID and
   password, save. The device reboots and connects (you can do this at your desk - the credentials
   are stored and used when the network is in range).
3. Hand over and let the client enter the 6-digit code on the OLED in **their own**
   https://xiaozhi.me console (`Add device`). Binding is per account and cannot be done for them.
4. Test one full voice round-trip before leaving.

To change Wi-Fi later: power the device off, hold BOOT, power on, release when the OLED shows the
hotspot, then repeat step 2. Never hand over a device with your own Wi-Fi profile or console
account, and do not reflash after provisioning unless you intend to redo the setup.

---

## 10. Reference links

- Online builder: https://xiaozhi.me/console/firmware-builder
- Console / agents: https://xiaozhi.me/console/agents
- Classic ESP32 hardware page: https://docs.xiaozhi.me/en/hardware/breadboard-esp32.html
- Flashing guide: https://docs.xiaozhi.me/en/firmware/flashing.html
- Wi-Fi and binding: https://docs.xiaozhi.me/en/getting-started/wifi-and-binding.html
- Firmware source: https://github.com/78/xiaozhi-esp32

---

## 11. Photos

| | |
|---|---|
| ![Front panel](docs/photos/device-front.jpg) | ![OLED listening](docs/photos/oled-listening.jpg) |
| Front panel: OLED, speaker, INMP441 mic (left), wake button (right) | OLED showing the **Listening...** state |
| ![Inside assembly](docs/photos/inside-assembly.jpg) | ![Inside, powered](docs/photos/inside-powered.jpg) |
| ESP32 on perfboard with the MAX98357A amp, speaker and wiring | Powered up inside the enclosure |
| ![Side view](docs/photos/side-usb.jpg) | |
| Side view with the USB power/flash port | |

---

## 12. Firmware source and license

The firmware images in `firmware/dist/` are built from the open-source
[XiaoZhi ESP32](https://github.com/78/xiaozhi-esp32) project (v2.6.0, board
`bread-compact-esp32`, SSD1306 128x64), which is released under the
[MIT License](https://github.com/78/xiaozhi-esp32/blob/main/LICENSE).
The XiaoZhi project is the upstream source for the device firmware; this
repository contains the Drishti Lab Assistant build selection, wiring,
flashing helpers and handover documentation for it.
