# Copyright and Disclaimer
Copyright: Scott Hanson

This documentation describes Open Hardware and is licensed under the CERN Open Hardware License Version 2 - Strongly Reciprocal. (CERN-OHL-S)

You may redistribute and modify this documentation under the terms of the CERN OHL-S-v2 (https://ohwr.org/cern_ohl_s_v2.txt). This documentation is distributed WITHOUT ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING OF MERCHANTABILITY, SATISFACTORY QUALITY AND FITNESS FOR A PARTICULAR PURPOSE. Please see the CERN OHL v2-S for applicable conditions

**Under CERN OHL-S-v2, derivative work must be publicly released as defined in subsection 3.3**

# PB 16v2

The PB 16v2 is a surface mount(SMD) version of the original PB16. The updated PB 16v2 has 16 local pixel ports, one remote receiver port(4 remote ports), a 16 port expansion, and 2 serial ports. A total of 36 pixel outputs. All the design files are open source and available on github.

### Features
* Powered by FPP Falcon Player
* Standalone/Master/Remote/Bridge Support
* 16 3-Wire Pixel Ports
* 1 RJ-45 Connector for a remote differential port.
* 700 pixel per output at 40 FPS or 1300 at 20 FPS
* 2 DMX Serial Outputs
* 1 RJ-45 Connectors with DMX/LOR Wiring Support
* Fused Powered DMX Output
* USB port for Ethernet,WIFI, or Audio
* OLED Display header
* Adafruit Real Time Clock Header Connector
* 2 pin GPIO Header for Push Button or Relay Support
* 5v - 24v Vin Support
* Expansion Header for additional 16 pixel outputs, Supports Falcon(v3) Expansion Boards

### Purchase
I (Scott) have a limited quantity of fully assembled PCB's available for purchase. PM me if interested.

### Ordering v2.3

Use these three files together for assembly review.

* [Gerbers and drills](jlcpcb/production_files/GERBER-PB_16.zip)
* [Assembly BOM](jlcpcb/production_files/BOM-PB_16.csv)
* [Placement file (CPL)](jlcpcb/production_files/CPL-PB_16.csv)

Both lists cover 105 references. Skip the older `jlcpcb/assembly` pair, which still includes SW3 and the 245. The [parts workbook](PB_16_BOM.ods) includes manual purchases. The [schematic export](PB_16.csv) includes excluded items.

**Hold the order at J24.** The board has two rows of 12. [C9138](https://www.lcsc.com/product-detail/C9138.html) and S9175-ND (SBH11-PBPC-D20-ST-BK) both specify two rows of 20. Confirm a 2×12 header, key orientation and mating cable before ordering. Matching designators will miss this.

* Check U4 and U5 for [C436096](https://www.lcsc.com/product-detail/C436096.html), SN74HCT541PWR in TSSOP-20. Reject C133641 (245). The Digi-Key entry is a separate onsemi part.
* For manual purchases, hold R1/R2 and R3. The board and assembly BOM say 2.2 kΩ and 330 Ω respectively. The workbook values and the listed manufacturer numbers point to 1 kΩ and 120 Ω.
* Skip the SW4 workbook code CKN10723CT-ND (surface mount). Check K3-2235D-F1 against the custom through-hole pattern. For C2, check clearance for the assembly part C3338 (7.7 mm tall).
* In parts review, verify the LCSC column mapped correctly and decide who fits U1 and U3 (blank codes). Check all selected parts, omissions, polarity and pin 1 in placement review.

*Modified 2026-12-29 under [CERN-OHL-S-2.0](../LICENSE). We added this ordering note, synchronized U4/U5 sourcing fields in the two output sheets, PCB, CSV and workbook, and corrected the workbook heading and C1/C2 values. Original work by Scott Hanson.*

## [Part BOM](https://github.com/computergeek1507/PB_16/raw/master/PB_16v2_SMD/PB_16_BOM.ods)

## [Interactive BOM](https://computergeek1507.github.io/PB_16/PB_16v2_SMD/bom/ibom)

![Image of PB 16v2](https://github.com/computergeek1507/PB_16/raw/master/PB_16v2_SMD/Real_PB_16v2.jpg)

----
## Changelog

v2.3
----
* 2026-02-09
* Switched to TSSOP-20 for U4 & U5.
* Switched Pixel Outputs to Dual 3.5mm/3.81mm Pads.
* Switched Expansion Header to 24pin Falcon V4 pinout.
* Removed OLED Slide Switch.
* Removed Top Solder pour.

v2.2
----
* 2022-06-05
* Updated 5V regulator to "Universal" footprint to support different regulators.
* Switched to 603 Resistors and Capacitors
* Added Logo

v2.1
----
* 2022-05-26
* Switched to surface mount 33ohm resistors on pixel outputs.

v2
----
* 2020-08-11 (publicly released 2022-01-22)
* First SMD version.
* Based off PB16v1.
* Used 805 Resistors and Capacitors
* Changed one RJ45 port to new differential output.
* Added Power Controller to USB port.
* Added TVS Diodes to USB port.