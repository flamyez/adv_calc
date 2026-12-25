# adv_calc

```text
             .___                             .__          
 _____     __| _/__  __           ____ _____  |  |   ____  
 \__  \   / __ |\  \/ /  ______ _/ ___\\__  \ |  | _/ ___\ 
  / __ \_/ /_/ | \   /  /_____/ \  \___ / __ \|  |_\  \___ 
 (____  /\____ |  \_/            \___  >____  /____/\___  >
      \/      \/                     \/     \/          \/ 
```

A keyboard-driven scientific calculator for the **M5Stack Cardputer ADV**. Solve an equation, convert units, or plot a function on the 240 × 135 display.

[Download the v2.2 firmware](https://github.com/flamyez/adv_calc/releases/tag/v2.2)

## Calculator

Type an expression and press **Enter**. Open the function menu with **Fn** to insert functions and constants. Use **Ans** to carry the last numeric result into the next calculation.

| Try | Result |
| --- | --- |
| `Sin(30)` in degree mode | `0.5` |
| `x^2=16` | Both real roots, −4 and 4 |
| `(x^2)^4` | `x^8` |

When the calculator can locate an error, it highlights the offending part of the expression. To unwrap a function, place the cursor in its name and press **Del**. For example, `Sin(2+3)` becomes `2+3`.

Both the Cardputer and the web calculator show reduced fractions alongside decimal results. For example, `6/9*5/10` gives `1/3 = 0.3333333333`.

## Unit converter

Press **Fn** to choose units. Move left or right to pick a category and up or down to pick a unit. Press **Enter** on the source unit, then on the destination unit. For example, select **Data → GiB → MiB** and enter `1` to get `1024`.

The 11 categories are length, mass, temperature, volume, time, area, pressure, energy, power, angle, and data size.

## Graphs

Enter a function of `x`, such as `Sin(x)` or `x^2-4`, and press **Enter** to plot it. Hold **Ctrl + arrow** to pan. Use **Ctrl + plus** or **Ctrl + minus** to zoom.

## Wi-Fi calculator

Use the Cardputer as a local calculator server for a phone, tablet, or computer. The device runs the calculations and serves the entire page, so you can use it offline.

1. Press **Tab**, select **Wi-Fi**, and press **Enter**.
2. Choose **Create AP** to start a hotspot or **Join Wi-Fi** to use an existing network. Press **Enter** to edit a field and **Enter** or **Esc** to finish. Leave the password blank for an open network.
3. Choose **Auto IP** and a port, or set a custom address. Select **Start host**.
4. Connect your phone or computer to the same network and open the URL shown on the Cardputer.

Anyone on that network can use the calculator while the host is running. The host screen lists active browser IPs. Press **Enter** to stop hosting or switch to another tab.

## Navigation and settings

- **Tab** focuses the bottom row of icons. Use **← / →** to choose a screen, **Enter** to open it, or **Tab** again to cancel.
- **Hold Opt** to see the controls for the current screen.
- **Hold ← / →** to move through an expression. **Hold Del** to erase repeatedly.
- In **Settings**, choose a theme, adjust brightness and dimming, set the startup angle mode, or switch between live and on-demand calculation. If the SD card and internal memory contain different settings, you can choose which copy to keep.

## Screenshots

| Calculator | Unit converter |
| --- | --- |
| ![Calculator on the Cardputer ADV](screenshots/calculator.jpg) | ![Unit converter on the Cardputer ADV](screenshots/converter.jpg) |
| **Graph plotter** | **Theme settings** |
| ![Function graph on the Cardputer ADV](screenshots/graph.jpg) | ![Theme settings on the Cardputer ADV](screenshots/themes.jpg) |

## Installation

Download `adv_calc-v2.2.bin` from the release above. It is a merged image for the Cardputer ADV with 8 MiB of flash. Writing it at offset `0x0` replaces the installed firmware and overwrites settings stored in internal flash.

Connect the device over USB and substitute its serial port for `COM3` if needed.

```sh
esptool.py --chip esp32s3 --port COM3 write_flash 0x0 adv_calc-v2.2.bin
```

## Build from source

Install the Espressif ESP32 board package and the M5Cardputer library with its dependencies. Clone the repository into a folder named `adv_calc`. From that folder, run:

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=8M,PartitionScheme=default_8MB .
arduino-cli upload --port COM3 --fqbn esp32:esp32:esp32s3:FlashSize=8M,PartitionScheme=default_8MB .
```

## License

The firmware uses the [MIT License](LICENSE). IBM Plex Mono uses the [SIL Open Font License](fonts/OFL.txt).
