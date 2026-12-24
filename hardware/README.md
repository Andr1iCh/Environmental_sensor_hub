# Carrier PCB revisions

| Revision | Altium source | Manufacturing package |
| --- | --- | --- |
| **1.0** | [Project at tag `v1.0.0`](https://github.com/Andr1iCh/Environmental_sensor_hub/tree/v1.0.0/hardware/altium) | [hw-v1.0](releases/hw-v1.0/) |
| **1.1** | [Project](altium/altium.PrjPcb) | [hw-v1.1](releases/hw-v1.1/) |

The [bill of materials](../docs/BOM.md) lists carrier parts by revision and the shared system and enclosure parts.

## Export a hardware release

1. Open the PCB project for the target revision in Altium Designer. Save the schematic and PCB, repour the polygons, and run the PCB Design Rule Check. Check the revision marking in the top legend and confirm the board outline and output origin.
2. With the PCB active, use **File → Fabrication Outputs → Gerber X2 Files**. Export top and bottom copper, top and bottom solder mask, top legend, and the board profile. Use **File → Fabrication Outputs → NC Drill Files** for separately plated and non-plated holes. Use the same coordinate origin and units for both exports.
3. Open the exported layers and both drill files together in a Gerber viewer. Check the outline, layer alignment, plated holes, mounting holes, and revision text. Package the verified files at the root of `gerber.zip` using the names below.
4. Export the schematic with **File → Smart PDF** and select the schematic sheet. Export the PCB assembly drawing through **File → Assembly Outputs → Assembly Drawings** with **Microsoft Print to PDF** selected. Export the board and its component models through **File → Export → STEP 3D**.
5. Export the carrier BOM through **Reports → Bill of Materials**. Include Comment, Description, Designator, Footprint, LibRef, and Quantity. Match values and quantities to the revision’s [purchasing list](../docs/BOM.md), which also provides ordering specifications. Include `BOM.xlsx` with the release. The Markdown BOM also covers system and enclosure parts.

| File in `hardware/releases/hw-v1.1/` | Contents |
| --- | --- |
| `gerber.zip` | Gerber and NC drill files |
| `BOM.xlsx` | Carrier BOM |
| `RPi5_Sensor_Carrier_schematics.pdf` | Schematic |
| `RPi5_Sensor_Carrier_assembly.pdf` | Drawing showing component placement |
| `RPi5_Sensor_Carrier.step` | 3D assembly of the carrier |

| Output | Name inside `gerber.zip` |
| --- | --- |
| Top and bottom copper | `RPi5_Top.gbr`, `RPi5_Bot.gbr` |
| Top and bottom solder mask | `RPi5_TopMask.gbr`, `RPi5_BotMask.gbr` |
| Top legend and board profile | `RPi5_TopSilk.gbr`, `RPi5_Board.gbr` |
| Plated and non-plated NC drill | `RPi5_Plated_Drill.txt`, `RPi5_NoPlated_Drill.txt` |
