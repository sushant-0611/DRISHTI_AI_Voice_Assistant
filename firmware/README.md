# Firmware from source (optional)

The normal setup uses the online builder at https://xiaozhi.me/console/firmware-builder and needs
nothing from this folder. Build from source only to change pins, rename the board, or modify code.

## What you need

- ESP-IDF **v6.0.1 or newer** - `release/v6.1` branch recommended. ESP-IDF 5.x is no longer
  supported by this firmware.
- Windows: the Espressif-IDE installer or the VS Code ESP-IDF extension.
- USB driver for your board's serial chip (CP2102 or CH340 on most 30-pin DevKit clones).

## Build and flash

```sh
git clone --recursive https://github.com/78/xiaozhi-esp32.git
cd xiaozhi-esp32

# ESP-IDF must be active in this shell (idf.py on PATH)
idf.py set-target esp32
idf.py menuconfig
```

In `menuconfig`:

- `Xiaozhi Assistant` -> `Board Type` -> **Bread Compact ESP32**
- `Xiaozhi Assistant` -> OLED display type -> **SSD1306 128x64** (128x32 for the short variant)
- Wake word: leave **off** (classic ESP32 has no PSRAM for on-device wake models)

Then:

```sh
idf.py -p COM5 flash monitor
```

`COM5` is an example - use the port shown in Device Manager. Close other serial monitors first.
If flashing cannot connect, hold **BOOT**, tap **EN/RST**, release **BOOT**, then retry.

## Final image for production flashing

```sh
idf.py build
python -m esptool --chip esp32 merge-bin -o merged-binary.bin \
  --flash-mode dio --flash-size 4MB \
  0x1000 build/bootloader/bootloader.bin \
  0x8000 build/partition_table/partition-table.bin \
  0xd000 build/ota_data_initial.bin \
  0x10000 build/xiaozhi.bin \
  0x300000 build/assets.bin
```

`build/flash_args` is the authoritative offset list for the selected partition table - read it
before merging (the assets line name can differ between versions). Layout of the official v2.6.0
image, checked from the flashed binary: bootloader 0x1000, partition table 0x8000, NVS 0x9000
(16 KB), otadata 0xd000, phy_init 0xf000, app 0x10000 (3008 KB), assets 0x300000 (1 MB).

## Changing pins

Pins live in `main/boards/bread-compact-esp32/config.h`. A snapshot of the current file is in
[bread-compact-esp32-config.h](bread-compact-esp32-config.h) for reference. After editing, rebuild.

Rules when changing pins:

- Keep mic and speaker on separate I2S ports (simplex mode) - this board defines
  `AUDIO_I2S_METHOD_SIMPLEX`.
- Do not use GPIO6-GPIO11 (flash) or GPIO34-GPIO39 (input only).
- GPIO0 is the BOOT button and a strapping pin; GPIO15 is also a strapping pin (the OLED pull-up
  keeps it high, which is why it works).
- Maximum mic sample rate in this config: 16 kHz input, 24 kHz output. Keep these values.

## Wake / sleep button

The stock firmware already registers three buttons in `main/boards/bread-compact-esp32/`:

| Pin | Stock role |
|-----|------------|
| GPIO0 (BOOT, onboard) | Toggle chat state; during startup, start Wi-Fi provisioning |
| GPIO19 | "ASR button": `WakeWordInvoke()` - wake when idle, stop listening, stop a reply |
| GPIO5 (touch) | Push-to-talk while held |

**External button:** wire a momentary button between **GPIO19** and **GND**. The button driver in
`main/boards/common/button.cc` enables the internal pull-up and reads active-low, so no external
resistor is needed. Use diagonal legs on 4-leg tactiles - legs on the same side are internally
connected, which leaves the line permanently low and the click handler never fires. GPIO0 is not
broken out on 30-pin DevKit headers, which is why GPIO19 is the practical pin for a panel-mounted
button. Do not hold BOOT (GPIO0) low at power-up - that enters download mode.

`WakeWordInvoke()` covers wake and sleep: idle -> wake, listening/speaking -> stop, so one button
is a full toggle. The one difference from BOOT is that GPIO19 does not start Wi-Fi provisioning.
If you want identical behavior, change the registration in the board file:

```cpp
asr_button_.OnClick([this]() {
    Application::GetInstance().ToggleChatState();
});
```

## Boot behavior

- Firmware connects to the official XiaoZhi OTA/server by default; no URL change needed.
- Wi-Fi provisioning uses the device hotspot (`Xiaozhi-...`, http://192.168.4.1).
- Device activation: 6-digit code on the OLED, entered at https://xiaozhi.me/console/.

## Known limits (classic ESP32, 4 MB, no PSRAM)

- No on-device wake word; use the external button on GPIO19 (or BOOT) as the wake/sleep toggle.
- No camera and no AEC/realtime duplex features that need PSRAM.
- Speech-to-text, LLM and text-to-speech all run in the cloud, so keep the Wi-Fi link stable.
