# Sidecar

A small Bluetooth touchscreen that sits beside a Windows 11 PC. It shows live hardware performance and controls whatever media is playing.

Built on the nRF52840 DK with Zephyr RTOS and LVGL, as a final project for the 2025-2026 run of [Embedded in Embedded (EiE)](https://embeddedinembedded.com/).

## Features

| Page | What it does |
|---|---|
| **Performance Metrics** | CPU usage, temperature, power and clock speed; GPU usage and temperature; RAM usage; network download and upload |
| **Computer Details** | PC name, CPU, GPU and RAM speed |
| **Media Controls** | Play/pause, next, previous, volume up and volume down |

Tap a card on the main menu to open its page. Press **Button 1** on the DK to go back.

## How it works

The board is a BLE peripheral (GATT server), and a Python script on the PC is the client.

- **PC to board:** the script writes hardware metrics to the board about once a second.
- **Board to PC:** tapping a media button sends a one-byte notification, and the script presses the matching Windows media key.

The script has to be running for both.

## What you need

**Hardware**
- [nRF52840 DK](https://docs.nordicsemi.com/bundle/ps_nrf52840/page/keyfeatures_html5.html)
- Adafruit 2.8" TFT Touch Shield v2 (capacitive touch)

**Software**
- Windows 11 with Bluetooth
- A [Zephyr development environment](https://docs.zephyrproject.org/4.2.0/develop/getting_started/index.html) (Zephyr 4.2.0)
- Python 3
- [HWiNFO64](https://www.hwinfo.com/) for temperatures, power, clock speeds and GPU readings

## Getting started

### 1. Set up the workspace

```powershell
west init -m https://github.com/Cealrglario/embedded_in_embedded_2026 --mr main sidecar-workspace
```

```powershell
cd sidecar-workspace
```

```powershell
west update
```

### 2. Build and flash

Run these from the repository folder inside the workspace:

```powershell
west build -b nrf52840dk/nrf52840 app --shield adafruit_2_8_tft_touch_v2
```

```powershell
west flash
```

### 3. Start the PC script

1. Open HWiNFO64 in sensors mode and enable **Shared Memory Support** in its settings. The free version turns this off after 12 hours, so you may need to enable it again.
2. Install the Python packages:

   ```powershell
   python -m pip install -r gatt_client/requirements.txt
   ```

3. Run the script:

   ```powershell
   python gatt_client/gatt_client.py
   ```

The script finds the board by its Bluetooth name, `EiE 6248 Hardware Monitor`, and reconnects if the link drops. A value it can't read shows as `N/A`.

## Project layout

| Path | Contents |
|---|---|
| `app/src/main.c` | Hardware and Bluetooth startup, main loop |
| `app/src/state_machine.c` | Pages and the transitions between them |
| `app/src/ui_helpers.c` | Styles and reusable UI elements |
| `app/src/ui_callbacks.c` | What happens when something is tapped |
| `app/src/ble_peripheral.c` | GATT service and characteristics |
| `drivers/` | Button, LED and LVGL data object drivers |
| `gatt_client/` | The PC script |
| `doc/` | EiE course lessons |

## Troubleshooting

- **The script says `Device not found`:** check that the board is powered and showing "Waiting to connect...".
- **A characteristic is not found after changing the firmware:** turn Windows Bluetooth off and on.
- **Temperatures or GPU readings show `N/A`:** check that HWiNFO64 is running with Shared Memory Support enabled.

## License

[GPL-3.0](LICENSE)
