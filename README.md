# Leonardo HID Mouse Bridge

Connect a USB mouse to a MAX3421E USB Host Shield and use an Arduino Leonardo
to present it to the computer as a standard HID mouse.

The USB Host Shield Library's default [HIDBoot mouse parser](https://github.com/felis/USB_Host_Shield_2.0/blob/1.7.0/hidboot.h)
exposes the three boot mouse buttons and X/Y deltas. It has no wheel field
([upstream issue #853](https://github.com/felis/USB_Host_Shield_2.0/issues/853)).
This bridge reads the Report Descriptor for each candidate HID interface.
It uses the declared usages, report IDs, widths and offsets to find supported
controls.

- Relative X/Y, vertical wheel and Consumer AC Pan.
- Up to eight buttons in the output descriptor. Application and OS mappings vary.
- Descriptor-driven HID mouse input from a composite USB device.
- Explicit boot-protocol fallback when a boot mouse's report descriptor is absent
  or the descriptor request stalls. The standardized boot packet has no wheel.
- Bounded buffering, packet splitting, and button release on disconnect.

## Hardware

Use an Arduino Leonardo with an ATmega32U4 and a MAX3421E shield wired for
USB Host Shield Library 2.0. Connect the mouse or a compatible USB receiver to
the shield's USB-A port. Connect the Leonardo's micro-USB port to the computer.
Seat the ICSP header for SPI and use the shield's documented power
connections. See [hardware setup](docs/hardware-setup.md).

```mermaid
flowchart LR
    Physical["Physical USB mouse or receiver"] --> Shield["MAX3421E host controller"]
    Shield --> Discover["USB configuration scan"]
    Discover --> Decode["HID report descriptor and decoder"]
    Decode --> Queue["Ordered mouse report queue"]
    Queue --> HID["Leonardo USB HID mouse"]
    HID --> PC["Computer"]
```

## Build

Build with Python 3 and Arduino CLI 1.6.0. The script installs Arduino AVR
Boards 1.8.8 and USB Host Shield Library 2.0 1.7.0 into an isolated directory.
It writes the application HEX and debug ELF to `build/firmware/` using the
standard Leonardo USB identity.

```sh
python scripts/build.py
```

In Arduino IDE, install the same board core and library versions. Open
`firmware/LeonardoHIDMouseBridge/LeonardoHIDMouseBridge.ino`, choose **Arduino
Leonardo**, and select **Verify**. Use a stock Arduino AVR board definition.
The PC-facing HID report uses Arduino AVR PluggableUSB.

The build command never uploads. First preserve and verify the working
application and EEPROM. Then use the selected Leonardo port in the separate
upload command.

```sh
arduino-cli --config-file build/arduino/arduino-cli.json upload \
  --fqbn arduino:avr:leonardo --port <verified-port> --verify \
  --input-file build/firmware/LeonardoHIDMouseBridge.ino.hex
```

See [upload and rollback](docs/upload-and-rollback.md) for restoration and the
hardware regression checklist.

## Tests and compatibility

```sh
python scripts/test.py
python scripts/test.py --sanitize
python scripts/format.py
```

Native tests require a C++ compiler. The `--sanitize` flag enables AddressSanitizer
and UndefinedBehaviorSanitizer. Formatting uses clang-format 18. Tests cover the GM08
descriptor reconstructed from Windows HID metadata, synthetic USB and HID
descriptors, malformed reports, reconnect state and deterministic fuzzing.

| Input | Evidence for 0.1.0 |
| --- | --- |
| MSI GM08 with Leonardo and MAX3421E | [Hardware-tested on Windows 10](docs/verification.md). |
| Wheel-less, boot, numbered and non-byte-aligned layouts | Automated fixtures. |
| Direct wired HID mice and standard receiver mouse interfaces | Expected within the documented limits. Individual models are untested. |
| Bluetooth-only or vendor-only devices, hubs and absolute digitizers | Unsupported. |

See the [compatibility matrix](docs/compatibility.md) for device and fixture details.

## Limits and measurements

The Leonardo build uses **19,802 of 28,672 bytes of application Flash** and
**1,272 of 2,560 bytes of static SRAM**. See
[architecture](docs/architecture.md) for polling and queue limits. Input
supports low- and full-speed devices directly attached to the shield. HID
reports must fit in a single interrupt packet of up to 64 bytes.
Proprietary protocols, USB hubs, Bluetooth-only input, keyboard forwarding and
device configuration protocols are outside this implementation. Extra buttons
and horizontal scrolling depend on the device descriptor and PC software.
Physical forwarding latency and sustained report rate have yet to be measured
for this firmware.

Include the mouse model, USB interface and reproduction steps when reporting
a compatibility issue. See [troubleshooting](docs/troubleshooting.md) and
[CONTRIBUTING.md](CONTRIBUTING.md).

Project files are MIT-licensed. Combined firmware distribution includes
GPLv2/LGPL components and corresponding source. See [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## References

- [USB Host Shield Library 2.0](https://github.com/felis/USB_Host_Shield_2.0)
- [Arduino AVR core](https://github.com/arduino/ArduinoCore-avr)
- [Arduino Mouse](https://github.com/arduino-libraries/Mouse), used by the GM08 prototype
- [USB-IF HID specifications and usage tables](https://www.usb.org/hid)
