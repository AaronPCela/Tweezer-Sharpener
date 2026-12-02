# Mini Tweezer Sharpener

<img width="1036" height="908" alt="image" src="https://github.com/user-attachments/assets/308f521e-ed98-4d55-93d0-de7036d4c6ae" />

A desk top tweezer sharpner. This repository includes a FreeCAD mechanical model, a KiCad PCB, and ESP32-C3 firmware that provides an OLED speed interface.

It also includes the following:

- platter with replaceable sanding disk
- ESP32 C3 SuperMini controller
- Potentiometer speed control
- OLED display
- Power indicator
- FreeCAD source model
- KiCad schematic, PCB, Gerber, drill, and 3D library files

All the files needed to print and manufacture are located in `.\Manufacture`.

This is the PCB Schematic: [![View PCB on KiCanvas](https://hack.club/pcb-badge)](https://kicanvas.org/?repo=https://github.com/AaronPCela/Tweezer-Sharpener/blob/main/PCB/Mini_Tweezer_Sharpner_KiCad/Mini_Tweezer_Sharpner_KiCad.kicad_pcb))

### Main controller

- ESP32 C3 SuperMini
- ESP-IDF target: `esp32c3`
- Board flash configuration: 2 MB
- Framework: ESP-IDF 6.1.1

### Firmware connections

These are the proper wiring connections to the ESP32 C3 SuperMini; they are handled by the PCB.

Potentiometer ADC -> GPIO0
Power LED -> GPIO1

OLED CS     -> GPIO3
OLED Clock  -> GPIO4
OLED MOSI   -> GPIO6
OLED rst    -> GPIO7
OLED DC     -> GPIO10

The OLED displays:

- `RPM: <value>` — potentiometer position scaled from 0 to 280 RPM
- `POT: <value>%` — potentiometer percentage
- A visual fill bar representing the potentiometer position

### Power

I am using the MeanWell IRM-10-5 to power my design. It provides 5V up to 2 amps converted from 120V AC. Because this project does use AC I have to warn any users to be extremely careful. I am by no means a professional. I am working with this component at my own disgression.

A battery pack I believe would also work--Should you use one, you may have to knock down voltages closer to 5 by using one or two 1N4001 diodes.

## Firmware

### Prerequisites

- ESP-IDF 6.1.1 or a compatible
- ESP32-C3-SuperMini with USB data support

### Build

To build the project `cd` into the firmware directory, set the target, and build:

```bash
cd Firmware/Tweezer-Sharpener
idf.py set-target esp32c3
idf.py build
```

Should you encounter a `wrong chipset selected` error message after running the commands above:

```bash
unset IDF_TARGET
idf.py set-target esp32c3
idf.py build
```

### Flash

Connect the board and flash it with:

```bash
cd Firmware/Tweezer-Sharpener
idf.py flash monitor
```

If the ESP is not found, you can use the port with the command

```bash
idf.py -p /dev/ttyUSB0 flash monitor
```

## Building the Device

### Parts

Get the list of parts from the BOM. The PCB should be ordered from a PCB manufacturer.

As for the enclosure, it was designed with the intention of building in the plug. This means that the enclosure must be printed where
you can acess it to put in the part mid-print.

Here are the steps for assembly:

1. Place in the motor first into the assembly box and tighten the screws at the top.

2. Push the heat inserts into the 4 pertruding points inside of the inclosure.

3. After soldering the PCB, place it into the bottom and add the screws.
    - Remember to add the switch circuit before you screw it in!

4. Place the feet, use superglue, heat, whatever you believe the best form of adhesion is.

5. One at a time, hold the foot you just adhered and push in one of the rubber feet purchased.

6. Slide in the bottom cover.

7. Place the platter on the motor shaft.

8. Cut out a 2" circle from the stick-on 800 (or another) grit sandpaper.

9. Stick it onto the top of the platter.

10. Plug in the device and flip the switch.
