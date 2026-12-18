# adv_calc — Advanced Calculator for M5Stack Cardputer ADV

**v2.0 for Cardputer ADV** — [Download the firmware and read the release notes](https://github.com/flamyez/adv_calc/releases/tag/v2.0). The current Arduino sketch is [adv_calc.ino](adv_calc.ino). The guide below describes v1.3.


```
             .___                             .__          
 _____     __| _/__  __           ____ _____  |  |   ____  
 \__  \   / __ |\  \/ /  ______ _/ ___\\__  \ |  | _/ ___\ 
  / __ \_/ /_/ | \   /  /_____/ \  \___ / __ \|  |_\  \___ 
 (____  /\____ |  \_/            \___  >____  /____/\___  >
      \/      \/                     \/     \/          \/ 
```

A scientific calculator for the **M5Stack Cardputer ADV**, written in C++ (Arduino IDE).  
Supports arithmetic, equality checks, and linear equation solving — all on a device the size of a credit card.

---

## Features

### Arithmetic
Standard expressions with correct operator precedence, parentheses, and scientific functions.

```
7^2*9         →  = 441
3*Pi          →  =~ 9.42478
Sin(Rad(45))  →  =~ 0.707107
Sqrt(144)     →  = 12
```

![Arithmetic example](screenshots/arithmetic.jpg)

### Equality Check
Verify whether an expression is mathematically true or false.

```
Sin(90)*8*Pi = 23  →  False
2^8 = 256          →  True
Sqrt(9) = 3        →  True
```

![Equality check example](screenshots/equality.jpg)

### Linear Equation Solver
Solve for a single variable. Variable can be on either side of the equation.

```
7(x+6) = x     →  x = -7
2x + 3 = 6     →  x =~ 1.5
2 + 3 = x      →  x = 5
3*Pi = x       →  x =~ 9.4248
```

![Equation solver example](screenshots/equation.jpg)

### Built-in Function Menu
Press **Fn** to open the function picker: `Sin()` `Cos()` `Tan()` `Rad()` `Pi` `E` `Sqrt()`  
Navigate with **↑ ↓**, confirm with **OK**.

---

## Controls

| Key | Action |
|-----|--------|
| `OK` | Solve / evaluate |
| `DEL` | Backspace |
| `,` | Cursor left |
| `/` | Cursor right |
| `Caps` + `→` | Insert `/` (divide) |
| `Caps` + `↓` | Insert `.` (decimal point) |
| `Fn` | Open function menu |
| `Opt` | Toggle help screen |

---

## Installation

Download the latest `adv_calc-v1.3.bin` from [**Releases**](https://github.com/flamyez/adv_calc/releases/latest).

### Option A — SD card via Launcher *(recommended)*
No need to reflash every time — just swap the `.bin` on the SD card when you want to use it.

1. Copy `adv_calc-v1.3.bin` to the root of your SD card
2. Insert SD card into Cardputer ADV
3. Open Launcher → select the `.bin` → install

### Option B — Flash directly
Replaces whatever is currently on the device. Good if you don't use the Launcher.

**Using [web.esphome.io](https://web.esphome.io) (browser, no install needed):**
1. Connect Cardputer ADV via USB
2. Open web.esphome.io → **Install** → pick `adv_calc-v1.3.bin`
3. Done

**Using esptool (command line):**
```bash
esptool.py --chip esp32s3 --port COM3 --baud 1500000 \
  write_flash 0x0 adv_calc-v1.3.bin
```
Replace `COM3` with your actual port (`/dev/ttyUSBx` on Linux/Mac).

---

## Building from source

**Requirements:**
- Arduino IDE 2.x
- Board: `ESP32S3 Dev Module` (via Espressif ESP32 board package v3.x)
- Flash Size: `8MB`
- Partition Scheme: `8M with spiffs`
- Library: [`M5Cardputer`](https://github.com/m5stack/M5Cardputer) ≥ 1.1.1 (includes M5Unified + M5GFX)

**Steps:**
1. Clone this repo
2. Open `adv_calc/adv_calc.ino` in Arduino IDE
3. Select board settings above
4. **Sketch → Export Compiled Binary** to get a `.bin`, or just **Upload** directly

---

## License

MIT — do whatever you want, just don't claim you wrote it from scratch.

MIT License

Copyright (c) 2026 flamyez

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
