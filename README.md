**Status**: finished and working.

**Soldering and assembly time**: about 4 hours (if you can solder well).

![](n-teller-xl-diy.jpg)

# n-teller-xl-diy

n-teller-xl-diy is an IoT device that displays the number of [checked-in participants and visitors](https://revspace.nl/N) at the hackerspace called [Revelation Space (or RevSpace)](https://revspace.nl).

It connects to the [RevSpace MQTT server](https://revspace.nl/MQTT) via WiFi using a Wemos D1 mini (ESP8266) or a Lolin S2 Mini (ESP32-S2).

It subscribes to [a few topics of interest](https://revspace.nl/MQTT#Topics) on that server:

- revspace/[doorduino](https://revspace.nl/Doorduino3)/checked-in: the current total of checked-in people.
- revspace/[state](https://revspace.nl/Spacestatus): the current state (open or closed) of the hackerspace.

# Demo

Try n-teller-xl-diy in your browser: <https://atoomnetmarc.github.io/n-teller-xl-diy/>

The firmware also runs on an emulated ESP32-S2 in the browser, with live or simulated data of the hackerspace. See [demo/README.md](demo/README.md).

# Schematic

[hardware/n-teller-xl-diy-schematic.pdf](hardware/n-teller-xl-diy-schematic.pdf)

# Bill of materials (BOM)

See the interactive BOM: [hardware/bom/](https://html-preview.github.io/?url=https://github.com/atoomnetmarc/n-teller-xl-diy/blob/main/hardware/bom/ibom.html)

You will also need:

- The PCB. See [hardware/gerber/](hardware/gerber/) for the Gerber files. Order it from a PCB manufacturer. You can also ask me for a bare PCB when I am at the [RevSpace](https://revspace.nl/) hackerspace. I may have some left. I sell them for €5 each.
- 4x 3D prints of `7-segment 2.3 inch.stl` in opaque colored plastic. Use Gyroid infill for strong screw holes.
- 1x 3D print of `n-teller-xl-diy-stand.stl` in the color of your choice.
- 16x M2x10 self-tapping hex screws to mount the four 7-segment 3D prints to the PCB.
- 3x M3x12 BHCS (button head cap screws) to mount the PCB to the 3D printed stand.
- About 28cm of white vinyl tape, 5cm wide, to stick onto the face of the 3D printed 7-segment digits. Or use some other thin white sticky plastic of 20x8cm.

# Render

![](pcb-front-render.png)

![](pcb-back-render.png)

# Assembly

There are no assembly instructions for this one. Just follow the BOM, look at the pictures on this page, and figure things out yourself.

Why? I made assembly instructions for the [n-teller](https://github.com/atoomnetmarc/n-teller) at https://revspace.nl/N-teller, but nobody used them. Everybody just asked what to do, even after I told them that there are instructions.

Use a 5V power supply that can provide at least 1A.

# Firmware

Compile and flash the firmware in the [firmware directory](firmware/). You need [PlatformIO](https://platformio.org/) for this. I recommend installing the [PlatformIO extension for VSCode](https://platformio.org/install/ide?install=vscode).

The firmware supports two boards that fit in the same socket. Select the PlatformIO environment for your board:

| Board | Environment |
| ----- | ----------- |
| Wemos D1 mini (ESP8266) | `d1_mini-serial` |
| Lolin S2 Mini (ESP32-S2) | `lolin_s2_mini-serial` |

The S2 Mini support is tested only in the [browser demo](demo/README.md), not on real hardware.

# Configure WiFi

1. Double press the reset button (somewhat slowly). The letters `AP` appear on the display.
2. Connect to the WiFi network with a name like `ntellerxl-895fd2`.
3. Go to http://192.168.4.1/ and configure your WiFi.

# (Frequently) Asked Questions

> Do I really need the level shifter?
>
> -- <cite>User that does not know that the high signal level of 3.3V is lower than the VIH (3.5V) of the SK6812</cite>

Oh, sure, because nothing says "reliable electronics" like ignoring basic signal integrity! No, you don't *really* need the level shifter. Just blob some solder on `JP1` and cross your fingers that your 3.3V signals magically play nice with those finicky SK6812s. But when your display starts glitching like it's possessed by a deranged hacker, don't you dare come whining to me - after all, you're the self-proclaimed expert who thought this was a brilliant idea. Good luck with that masterpiece!

On a serious note: yes, you need a level shifter. It depends on the batch of LEDs, and I had 2 batches of SK6812 LEDs. One batch worked with 3.3V on DIN, but only with VCC below 5.1V. The other batch did not work, even after I lowered VCC to below 4.5V.

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
