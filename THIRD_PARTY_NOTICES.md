# Third-party notices

The original project source and documentation use the MIT license. The
linked firmware distribution is provided under GPL version 2 to satisfy
the linked USB Host Shield library's GPL version 2 terms. That distribution
includes corresponding project source, build scripts, and the exact
library and Arduino core source used for the build.

| Component | Version and terms | Use |
| --- | --- | --- |
| [USB Host Shield Library 2.0](https://github.com/felis/USB_Host_Shield_2.0/tree/1.7.0) | 1.7.0. Linked host implementation includes GPL-2.0 files. Some headers grant GPL-2.0-or-later. Original file notices govern their own files. | MAX3421E, USB host transactions and device state. |
| [Arduino AVR Boards](https://github.com/arduino/ArduinoCore-avr) | 1.8.8. The linked core uses LGPL-2.1-or-later and retains individual file notices. | AVR startup, USB CDC, PluggableUSB and timing. Bundled SPI offers GPL-2.0 or LGPL-2.1. |
| [AVR GCC](https://gcc.gnu.org/) and [AVR Libc](https://avrdudes.github.io/avr-libc/) | Arduino-packaged GCC 7.3.0-atmel3.6.1-arduino7. Applicable GCC runtime components use the [GCC Runtime Library Exception](https://gcc.gnu.org/onlinedocs/libstdc++/manual/license.html). AVR Libc has BSD-style notices in its files. | Compiler toolchain and standard AVR runtime. |
| [Arduino CLI](https://github.com/arduino/arduino-cli) | 1.6.0, GPL-3.0-or-later. | Host-side build tool, not linked or redistributed in the firmware package. |
| [Arduino Mouse](https://github.com/arduino-libraries/Mouse) | LGPL-2.1-or-later. | Used by the separately preserved prototype and referenced in the docs. The new bridge does not link it. |
| [HIDAPI](https://github.com/libusb/hidapi) | GPL-3.0, BSD-style or the original HIDAPI license, as offered upstream. | Used externally to reconstruct the GM08 fixture from Windows HID metadata. No library code is bundled or linked here. |

See [GPL-2.0](licenses/GPL-2.0.txt) and [LGPL-2.1](licenses/LGPL-2.1.txt).
Upstream copyright statements remain with the corresponding source. The
device fixture contains protocol layout data and no proprietary MCU firmware.
