# E80_ADSB_RL

ADS-B 1090 MHz receiver based on the **Ebyte E80-900MBL-02** module with LR2021 transceiver and an STM32F103C8T6 microcontroller.

The firmware uses [RadioLib](https://github.com/jgromes/RadioLib) to receive ADS-B signals in OOK mode and outputs decoded Mode-S messages in AVR format for use with [Stratux](https://github.com/b3nn0/stratux).

## Features

- ADS-B reception at 1090 MHz using OOK modulation
- LR2021 transceiver controlled through RadioLib
- STM32F103C8T6 microcontroller
- Raw Mode-S message output in AVR format (56-bit and 112-bit frames)
- Simultaneous AVR data output through GPIO UART and USB serial
- Both serial interfaces operate at 38400 baud, 8N1
- Both output paths tested with Stratux
- No aircraft database or traffic management in the receiver itself

## Hardware

| Component | Description |
|---|---|
| Microcontroller | STM32F103C8T6 |
| Radio module | Ebyte E80-900MBL-02 |
| RF transceiver | LR2021 |
| Radio library | RadioLib 7.8.1 |
| Operating frequency | 1090 MHz |
| Modulation | OOK |

The E80 module uses an internal 32 MHz TCXO. The TCXO is supplied through DIO3 at 1.8 V.

## Pin Configuration

The following table describes the connections between the STM32F103C8T6 and the LR2021 radio module.

The LR2021 interrupt output DIO8 is connected to STM32 pin PA0 on the receiver board. This corresponds to the firmware configuration (`RADIO_IRQ PA0` and `radio.irqDioNum = 8`).

| Signal | STM32F103C8T6 pin |
|---|---|
| SPI MOSI | PA7 |
| SPI MISO | PA6 |
| SPI SCK | PA5 |
| RADIO_NSS | PA4 |
| RADIO_BUSY | PA3 |
| RADIO_NRST | PB0 |
| LR2021 DIO8 / RADIO_IRQ | PA0 |

### Serial and LED connections

| Function | STM32F103C8T6 pin |
|---|---|
| GPIO UART TX | PA9 |
| GPIO UART RX | PA10 |
| LED1 | PB13 |
| LED2 | PB12 |

The LED outputs are active LOW.

See [HARDWARE.md](HARDWARE.md) for the hardware connections and interface details.

## Software

### Dependencies

- Arduino IDE or compatible Arduino development environment
- STM32duino core for STM32F1
- [RadioLib](https://github.com/jgromes/RadioLib) version 7.8.1

RadioLib is an external dependency and is not included in this repository.

RadioLib is a separate third-party library licensed under the MIT License.
Copyright (c) 2018 Jan Gromes.

When installing or distributing RadioLib, its original copyright and license
notice must be retained. See the [RadioLib repository](https://github.com/jgromes/RadioLib)
and its [MIT license](https://github.com/jgromes/RadioLib/blob/7.8.1/license.txt).

### Main receiver parameters

| Parameter | Value |
|---|---:|
| RX frequency | 1090.0 MHz |
| Bitrate | 2000.0 kbps |
| RX bandwidth | 3076.0 kHz |
| Modulation | OOK |
| Output format | AVR |
| Message handling | Raw received Mode-S frames |

## AVR Output Format

The receiver outputs ADS-B messages in the common AVR text format:

```text
*8D3C66B49908C72E785C1AFCC42D;
*8D3C66B49908C82E585C1AA8DA1E;
*8D3C66B45887541E696BE0A23D41;
```

Each message consists of:

- `*` – start marker
- 14 hexadecimal characters for a 56-bit frame, or 28 hexadecimal characters for a 112-bit frame
- `;` – end marker

The receiver outputs the received Mode-S frames in AVR format; output is not restricted to DF17. The received frame data, including its CRC/parity field, is passed through unchanged.

## Stratux Integration

The E80 receiver provides ADS-B traffic messages to Stratux in AVR format.

Stratux processes the received messages and performs aircraft tracking, position calculations and traffic presentation using its own GPS data.

The E80 receiver does not maintain an aircraft database and does not calculate aircraft positions.

### RSSI forwarding

The firmware can append the received signal strength to each AVR message as an additional metadata field:

```text
*8D3C66B49908C72E785C1AFCC42D;ss=-85;
```

Here, `ss` is the E80 reception level in dBm. It is metadata added after the Mode-S frame; the hexadecimal frame itself, including its parity/CRC bits, remains unchanged.

The RSSI value is carried through the complete receive chain:

1. **E80 firmware:** measures the received signal strength and appends it as `ss=<dBm>` to the AVR output.
2. **Stratux:** reads the serial stream from `/dev/E80` at 38400 baud and forwards the complete message, including the RSSI field, to dump1090.
3. **dump1090:** parses the `ss=` field and makes the signal level available to Stratux.
4. **Stratux traffic display:** uses the forwarded signal level for the RSSI indication.

The corresponding implementation changes are linked above: [Stratux PR #479](https://github.com/fraktal-sb/stratux/pull/479) and [dump1090 PR #340](https://github.com/fraktal-sb/dump1090/pull/340).

### Data path

```text
Ebyte E80 / LR2021
       |
       v
STM32F103C8T6
       |
       v
ADS-B reception and decoding
       |
       v
AVR message output
       |
       v
GPIO UART or USB-UART
       |
       v
Raspberry Pi / Stratux
       |
       v
dump1090 interface
       |
       v
Traffic display
```

### Related repositories

| Repository | Purpose |
|---|---|
| Repository | Purpose |
|---|---|
| [E80_ADSB_RL](https://github.com/fraktal-sb/E80_ADSB_RL) | E80 receiver firmware and hardware documentation |
| [Stratux – E80-ADSB-RL branch](https://github.com/fraktal-sb/stratux/tree/E80-ADSB-RL) | Stratux modifications for receiving E80 AVR messages and forwarding RSSI |
| [dump1090 – e80-rssi branch](https://github.com/fraktal-sb/dump1090/tree/e80-rssi) | dump1090 changes for parsing and forwarding the E80 RSSI extension |

The implementation is documented in the corresponding pull requests:
- [Stratux PR #479 – E80 ADS-B receiver integration](https://github.com/fraktal-sb/stratux/pull/479)
- [dump1090 PR #340 – E80 RSSI support](https://github.com/fraktal-sb/dump1090/pull/340)

The Stratux branch contains the changes required to receive E80 data through either the Raspberry Pi GPIO UART or a USB-UART adapter. The dump1090 branch adds support for the RSSI metadata supplied by the E80 receiver.

### Serial interfaces

GPIO UART and USB serial are two independent AVR output interfaces and can operate simultaneously. Both have been tested with Stratux.

Both interfaces must use:

- Baud rate: **38400**
- Data format: **8N1**
- Data direction: E80 receiver → host

The Stratux integration uses `/dev/E80` for the serial interface selected on the Raspberry Pi. The `/dev/E80` symlink can point to only one Linux serial device at a time; use the relevant device path or a separate udev link if both ports are connected to the same host.

**Important:** USB debug text is a development/test-only mode. During normal operation, USB must carry the clean AVR traffic stream.

#### 1. Raspberry Pi GPIO UART

Connect the E80 board's UART output to the Raspberry Pi UART input:

| E80 board | Raspberry Pi |
|---|---|
| J2-7 `MCU_TXD` | GPIO15 / RXD, physical pin 10 |
| GND | GND, physical pin 6 |

Firmware initialization:

```cpp
GPIOSerial.begin(38400);
```

On the Raspberry Pi, `/dev/E80` points to:

```text
/dev/ttyAMA0
```

The corresponding udev rule is included in the Stratux repository in `10-stratux.rules`:

```udev
# E80 ADS-B receiver on GPIO UART
KERNEL=="ttyAMA0", SYMLINK+="E80"
```

The Stratux software detects `/dev/E80` and reads the AVR messages at 38400 baud.

This connection has been successfully tested with Stratux.

#### 2. USB-UART connection (CH340)

The E80 evaluation board provides a CH340 USB-UART adapter.

Connect the USB interface of the E80 board to a USB port on the Raspberry Pi.

The CH340 adapter is identified by the following USB vendor and product IDs:

| Attribute | Value |
|---|---|
| Vendor ID | `1a86` |
| Product ID | `7523` |
| Device | CH340 USB-UART converter |

On the Raspberry Pi, the adapter normally appears as `/dev/ttyUSB0`.

The corresponding udev rule is included in the Stratux repository in `10-stratux.rules`:

```udev
# E80 ADS-B receiver on USB-UART (CH340)
SUBSYSTEM=="tty", SUBSYSTEMS=="usb", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="7523", SYMLINK+="E80"
```

The rule creates the same device link:

```text
/dev/E80 -> /dev/ttyUSB0
```

Stratux reads the AVR messages through `/dev/E80` at 38400 baud, just as with the GPIO UART connection.

This connection has also been successfully tested with Stratux.

#### Important notes about the serial connections

- GPIO UART and USB serial can output AVR traffic simultaneously.
- Both interfaces must use 38400 baud, 8N1.
- The udev rules are maintained in the Stratux repository, in `10-stratux.rules`.
- Each Linux serial device should be read by only one process at a time. Stop Stratux before testing its device manually with a serial terminal.
- Keep USB debug text disabled during normal AVR traffic operation.

For further details about the Raspberry Pi installation, see [STRATUX.md](STRATUX.md).

## Installation and Configuration

1. Install the STM32 Arduino core and RadioLib 7.8.1.
2. Open `E80_ADSB_RL.ino` in the Arduino IDE.
3. Select the appropriate STM32F103C8T6 board and upload configuration.
4. Compile and upload the firmware.
5. Connect the receiver to the Raspberry Pi using either GPIO UART or USB-UART.
6. Configure the Stratux installation as described in [STRATUX.md](STRATUX.md).
7. Use the [Stratux E80-ADSB-RL branch](https://github.com/fraktal-sb/stratux/tree/E80-ADSB-RL).

The receiver configuration and hardware pin assignments are defined in the firmware.

## Project Status

| Feature | Status |
|---|---|
| LR2021 initialization | Working |
| ADS-B 1090 MHz OOK reception | Working |
| DF17 message output | Working |
| AVR output format | Working |
| Raspberry Pi GPIO UART connection | Successfully tested |
| Stratux traffic display via GPIO UART | Successfully tested |
| Raspberry Pi USB-UART connection (CH340) | Successfully tested |
| Stratux traffic display via USB-UART | Successfully tested |
| Simultaneous GPIO UART and USB serial AVR output | Successfully tested |

## Repository Structure

```text
E80_ADSB_RL/
├── E80_ADSB_RL.ino
├── README.md
├── HARDWARE.md
├── STRATUX.md
├── LICENSE
└── .gitignore
```

## Disclaimer

This project is experimental and intended for development and evaluation purposes.

It is not certified aviation equipment and must not be used as a primary or safety-critical source of flight information.

## License

The original source code and documentation of this project are licensed
under the MIT License. See the [LICENSE](LICENSE) file for details.

Third-party components, such as RadioLib, retain their respective licenses.
The MIT license in this repository applies only to this project's own
original files and does not replace third-party license notices.

## Acknowledgements

- [RadioLib](https://github.com/jgromes/RadioLib) by Jan Gromes
- [Stratux](https://github.com/b3nn0/stratux) open-source ADS-B receiver project
- Ebyte for the E80 module and documentation
