# Bill of materials

Use the carrier list for your board revision, then add the shared system and enclosure parts. Match the revision printed on the PCB to the manufacturing files.

## Carrier hw-v1.0

See the [v1.0 hardware package](../hardware/releases/hw-v1.0/) and its [BOM.xlsx](../hardware/releases/hw-v1.0/BOM.xlsx).

| Comment | Description | `Designator` | `Footprint` | LibRef | Quantity | Unit | Specification and purpose |
| --- | --- | --- | --- | --- | ---: | --- | --- |
| 0.1uF |  | `C1` | `CAP_RAD_2.54mm` | CAP | 1 | each | 100 nF; radial lead pitch 2.54 mm |
| RGB_LED |  | `J1` | `J_RGB_LED` | RGB_LED | 1 | each | RGB module/interface J1 |
| KY-004_button |  | `J2` | `J_BUTTON` | KY-004_button | 1 | each | KY-004 module/interface J2 |
| DS18B20 temperature sensor |  | `J3` | `J_DS18B20` | DS18B20 | 1 | each | DS18B20 sensor/interface J3 |
| BH1750 Light Sensor |  | `J4` | `J_GY-302` | GY-302_BH1750 | 1 | each | BH1750 GY-302 light sensor/interface J4 |
| Raspberry_Header |  | `J5` | `J_Raspberry_Header` | Raspberry_Header | 1 | each | Pi interface J5; 9 linked signals |
| GY-BME280 Barometer sensor |  | `J6` | `J_GY-BME280` | GY-BME280 | 1 | each | GY-BME280 temperature/humidity/pressure interface J6 |
| 4.7k |  | `R1, R2` | `RES_AXIAL_0.25W_P7.62mm` | RES | 2 | each | 4.7 kohm; 0.25 W; 7.62 mm lead pitch |

## Carrier hw-v1.1

See the [v1.1 hardware package](../hardware/releases/hw-v1.1/) and its [BOM.xlsx](../hardware/releases/hw-v1.1/BOM.xlsx). The purchasing specifications below include the exact RGB LED part number.

| Comment | Description | `Designator` | `Footprint` | LibRef | Quantity | Unit | Specification and purpose |
| --- | --- | --- | --- | --- | ---: | --- | --- |
| 100 nF | Ceramic capacitor | `C1, C2, C3, C4` | `CAP_0805` | CAP_0805 | 4 | each | 0805 MLCC, X7R, rated at least 6.3 V |
| 1 µF | Ceramic capacitor | `C5` | `CAP_0805` | CAP_0805 | 1 | each | 0805 MLCC, X7R, rated at least 6.3 V |
| BME280 | Humidity, pressure, and temperature sensor | `DD1` | `BME280_LGA8_2.5x2.5` | BME280 | 1 | each | Bosch BME280 IC, LGA-8 |
| BH1750FVI | Ambient light sensor | `DD2` | `WSOF6I_BH1750FVI` | BH1750FVI | 1 | each | ROHM BH1750FVI IC, WSOF6I |
| DS18B20 | 1-Wire temperature sensor | `DD3` | `TO92-3_P2.54mm` | DS18B20 | 1 | each | Analog Devices DS18B20+ in TO-92 |
| RGB LED | 5 mm common-cathode RGB LED | `HL1` | `LED_RGB_THT_D5mm_CC` | LED_RGB_CC | 1 | each | Kingbright WP154A4SUREQBFZGW |
| Raspberry_Header | Raspberry Pi interface | `J5` | `J_Raspberry_Header` | Raspberry_Header | 1 | each | 1 × 9 through-hole pin header, 2.54 mm pitch |
| 4.7 kΩ | Resistor | `R1, R2` | `RES_0805` | RES_0805 | 2 | each | 0805, 1% |
| 1 kΩ | Resistor | `R3` | `RES_0805` | RES_0805 | 1 | each | 0805, 1% |
| 220 Ω | Resistor | `R4, R5` | `RES_0805` | RES_0805 | 2 | each | 0805, 1% |
| 470 Ω | Resistor | `R6` | `RES_0805` | RES_0805 | 1 | each | 0805, 1% |
| KY-004 button | Sample button module and mating interface | `SB1` | `J_BUTTON` | KY-004_button | 1 | set | KY-004 module and a mating 1 × 3 through-hole connector, 2.54 mm pitch |

## Shared system parts

| Comment | Description | `Designator` | `Footprint` | LibRef | Quantity | Unit | Specification and purpose |
| --- | --- | --- | --- | --- | ---: | --- | --- |
| Raspberry Pi 5 | Raspberry Pi 5, 1 GB RAM | `SYS-001` | n.a. | System | 1 | each | Host board; mounted with 4 of the 10 M2x6 screws |
| Carrier PCB | Project sensor carrier, bare PCB for the selected revision | `SYS-002` | `RPi5_Sensor_Carrier` | Project hardware | 1 | each | 1.6 mm board; 4 M2x6 mounting screws |
| Raspberry Pi Active Cooler | Cooler with factory clips | `SYS-003` | n.a. | System | 1 | kit | Pi 5 cooling; factory mounting hardware included |
| USB-C power supply | 5.1 V, 5 A USB-C power supply | `SYS-004` | n.a. | System | 1 | each | External Pi power supply |
| microSD card | SanDisk 64 GB microSD | `SYS-005` | n.a. | System | 1 | each | Pi storage; accessible through the base arch |
| Dupont Female-Female | Nine individual J5 jumper wires | `SYS-006` | n.a. | Wiring | 9 | wires | Female-Female; installed routing uses 9 connections |
| USB-UART adapter | PL2303 micro V2 adapter | `SYS-007` | n.a. | Service equipment | 1 | each | External serial service/debug adapter |

## Enclosure parts

| Comment | Description | `Designator` | `Footprint` | LibRef | Quantity | Unit | Specification and purpose |
| --- | --- | --- | --- | --- | ---: | --- | --- |
| M2 x 6 screw | Phillips pan-head machine screw | `MECH-F001` | n.a. | Mechanical R5 | 10 | each | M2 x 0.4; L=6 mm under head; DIN 7985H / ISO 7045 |
| Base | Approved R5 base | `MECH-P001` | `base.stl` | Printed R5 | 1 | each | PLA; 0.4 mm nozzle / 0.2 mm layer; integrated PCB posts |
| Lid | Approved R5 lid | `MECH-P002` | `lid.stl` | Printed R5 | 1 | each | PLA; integrated snap-fit closure |
| KY-004 backing | Removable KY-004 support | `MECH-P003` | `KY_backing.stl` | Printed R5 | 1 | each | PLA; inserted in existing guides |
| RGB partition | Opaque light-isolation insert | `MECH-P004` | `RGB_partition.stl` | Printed R5 | 1 | each | Opaque black PLA; removable partition |
| Pi button pusher | Interchangeable Pi pusher | `MECH-P005` | `power_button_*.stl` | Printed R5 | 1 | installed | SHORT / NOMINAL / LONG; effective length step 0.15 mm |
| KY button pusher | Interchangeable KY-004 pusher | `MECH-P006` | `KY_button_*.stl` | Printed R5 | 1 | installed | SHORT / NOMINAL / LONG; effective length step 0.15 mm |
