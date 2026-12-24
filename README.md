# Environmental Sensor Hub

A Raspberry Pi 5 environmental logger running a custom Buildroot image. It records light, temperature, pressure, and humidity every 10 seconds, serves a local dashboard, and exports CSV logs as a ZIP archive.

<table align="center">
  <tr>
    <td><a href="assets/sensor-hub.jpg"><img src="assets/sensor-hub.jpg" width="306" height="257" alt="Assembled Environmental Sensor Hub in its 3D-printed enclosure"></a></td>
    <td><a href="assets/dashboard.png"><img src="assets/dashboard.png" width="462" height="257" alt="Local dashboard showing current readings and four history charts"></a></td>
  </tr>
</table>

[Build the image](#build-the-image) · [Boot and connect](#boot-and-connect) · [Design document](docs/design.pdf)

## Requirements

- **Hardware:** Raspberry Pi 5, microSD card and reader, USB-C power supply, and an assembled carrier PCB. Choose a [carrier revision](#carrier-revisions) and use its [bill of materials](docs/BOM.md).
- **Build host:** Linux or WSL2 with Git and the standard Buildroot host tools. The build was verified on Ubuntu 26.04 under WSL2.

On Ubuntu, install the build tools:

```bash
sudo apt update
sudo apt install build-essential git bash bc binutils bzip2 cpio file gawk gzip patch perl python3 rsync tar unzip wget
```

## Hardware Setup

### Carrier revisions

| Revision | Board design | Parts | Hardware files |
| --- | --- | --- | --- |
| **1.0** | Sensor and RGB LED module interfaces | [v1.0 BOM](docs/BOM.md#carrier-hw-v10) | [v1.0 files](hardware/releases/hw-v1.0/) |
| **1.1** | BME280, BH1750FVI, DS18B20, and RGB LED mounted directly on the PCB, with 0805 passives | [v1.1 BOM](docs/BOM.md#carrier-hw-v11) | [v1.1 files](hardware/releases/hw-v1.1/) |

Both revisions use the KY-004 sample button module and the same J5 pinout.

Wire the carrier PCB J5 header to the Raspberry Pi 5 J8 header with the power disconnected. The physical pin numbers refer to the Pi’s 40-pin header.

| Carrier J5 | Signal | Pi physical pin | GPIO |
| ---: | --- | ---: | ---: |
| 1 | 3.3 V | 1 | — |
| 2 | I²C SDA | 3 | 2 |
| 3 | I²C SCL | 5 | 3 |
| 4 | 1-Wire DQ | 7 | 4 |
| 5 | GND | 6 | — |
| 6 | LED red | 11 | 17 |
| 7 | LED green | 13 | 27 |
| 8 | LED blue | 15 | 22 |
| 9 | Sample button | 16 | 23 |

See the [v1.0 wiring diagram in the design document](docs/design.pdf#page=2) and the [enclosure assembly instructions](mechanical/README.md#assembly).

## Build the Image

```bash
git clone https://github.com/Andr1iCh/Environmental_sensor_hub.git
cd Environmental_sensor_hub
make image
```

The Makefile fetches the pinned Buildroot version (2026.08.2), loads the project configuration, and builds `rpi5-build/images/sdcard.img`.

### Optional Wi-Fi and SSH setup

```bash
./getimage
```

The script can add a Wi-Fi configuration and an SSH public key to a separate image. To enable Wi-Fi, copy the [example Wi-Fi configuration](br2-external/board/rpi5/rootfs-overlay/etc/wifi.conf.example) to a local file and set the country code, SSID, and password. For SSH, provide your OpenSSH public key (`.pub`). The default output is `rpi5-build/images/sdcard-personal.img`. Provisioning uses `sudo`. Run `./getimage --help` for options.

## Boot and Connect

1. Flash the chosen `.img` file to the microSD card. Flashing overwrites the card, including any existing measurement logs.
2. Insert the card, connect Ethernet or use the provisioned Wi-Fi, and power on the Pi. Ethernet uses DHCP.
3. Open the dashboard from a device on the same network.

| Access | Connection |
| --- | --- |
| Dashboard | Open [http://sensorhub.local/](http://sensorhub.local/) or use the device’s IP address. No login is required. |
| SSH | Run `ssh root@sensorhub.local` after provisioning your public key. Password authentication is disabled. |
| UART | Connect a 3.3 V USB-UART adapter to the dedicated debug connector at 115200 baud. Log in as `root`. The local console does not require a password. |

## Device Details

| Feature | Implementation |
| --- | --- |
| Sensor interfaces | BH1750 and BME280 over I²C, DS18B20 over 1-Wire, and the sample button and RGB status LED over GPIO |
| Sampling | Every 10 seconds, plus on-demand readings from the KY-004 button |
| Storage | CSV on a dedicated 256 MiB ext4 partition, with rotation at 8 MiB and up to seven archives retained |
| Dashboard | Live readings, 15-minute to 7-day history, and ZIP export of the active CSV and its archives |

## Development

| Command | Use |
| --- | --- |
| `make help` | List the available build targets |
| `make rebuild` | Rebuild the sensor daemon and CGI, then regenerate the SD image |
| `make defconfig` | Reload the project configuration |
| `make linux-reconfigure` | Reconfigure and rebuild the kernel |
| `make uboot-reconfigure` | Reconfigure and rebuild U-Boot |

Run `make image` after either reconfigure target to regenerate the SD image.

## Documentation

- [Design document](docs/design.pdf) — v1.0 hardware, boot flow, sampling, and storage estimates
- [Bill of materials](docs/BOM.md) and [sensor datasheets](docs/datasheets.md)
- Carrier PCB schematics for [v1.0](hardware/releases/hw-v1.0/RPi5_Sensor_Carrier_schematics.pdf) and [v1.1](hardware/releases/hw-v1.1/RPi5_Sensor_Carrier_schematics.pdf)
- [Altium source and hardware export instructions](hardware/README.md)
- [Enclosure assembly](mechanical/README.md) and [3D printing settings](mechanical/print/README.md)
