# clock_box
The [clock_box](https://betz-engineering.ch/open_hardware/clock_box/) is a handy little clock generator for the RF and digital electronics lab. This repo contains the firmware source-code for the CH32V203 microcontroller.

# Task list
Feature complete!

  - [x] OLED display
  - [x] Find the right-sized font
  - [x] Encoder and rocker switch
  - [x] Changing digits with encoder and rocker
  - [x] Write, Read, Initialize LMX
  - [x] Add back the millis() function to enable long-push button events
  - [x] Frequency plan generation
  - [x] Flash storage of last frequency
  - [x] Power control
  - [x] Show version on startup
  - [x] USB serial device
  - [x] Serial command parser
  - [x] Support floating point constants (f 1e9)
  - [x] SYSREF mode: divided clock on output B
  - [x] Use measured dBm power calibration table

# Building it
## Preparations
Install [platform.io](https://docs.platformio.org/en/latest/core/installation/methods/installer-script.html#installation-installer-script) as described.

Then inspect your clock_box to determine the hardware variant and PCB revision:

| **build_flag** | **Description**                                                                                                | **Where to find**                                     |
|----------------|----------------------------------------------------------------------------------------------------------------|-------------------------------------------------------|
| `PCB_REV`      | PCB revision (R-, R1, R2, ...)                                                                                    | Startup message in UI, USB serial, Printed on PCB |
| `HAS_SYNC_OUT` | PCB assembly variant:<br>0: A and B are Differential outputs<br>1: B is a divided version of A (SYSREF output) | Sticker on the back, /N visible in UI                 |

In linux you can get the USB serial easily:

```bash
lsusb -d 16c0:05e1 -v | grep iSerial
  iSerial                 3 R1_CDABA71A7ABEEE8439E339E3

# In this example, the PCB_REV is R1 (prefix to the serial)
```

Edit platform.ini and modify the `HAS_SYNC_OUT` and `PCB_REV` build_flags to match your hardware.

## Compiling and loading
Compile the firmware with

```bash
pio run
```

To put the clock_box in bootloader mode, keep the `BOOT0` button pushed while plugging in the USB cable.
The button is located in a small recess on the top-right-side of the clock_box. You will need a paper-clip, pen or small screw-driver to keep it pushed.
The power LED should turn on, the OLED should stay black and it should be possible to load the firmware with

```bash
pio run -t upload
```

## Debugging
For development work I was using a WCH-link E dongle connected to the debug header of the clock_box.
It is possible to see printf messages through the debug link like this:

```
pio run -e debug -t upload -t monitor
```

It is now also possible to enable logging in the normal USB serial terminal (works with debug and release builds):

```
pyserial-miniterm -e /dev/ttyACM0
  ?
  i = identify hardware & firmware
  l = toggle debug log output
  f = set / get frequency [Hz]
  p = set / get power level [0 - 63]
  r = set / get sync divider, 0 = off, 1 = copy

  l
  LOG ON

  f 100e6
  OK

    f_out: 100000000 Hz
    f_vco: 3200000000 Hz
     f_pd: 64000000 Hz
   ch_div: 32
    pll_n: 50
  pll_num: 0
  pll_den: 1
```
