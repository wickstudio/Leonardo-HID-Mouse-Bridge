# Verification of 0.1.0

## Build and source

Arduino CLI 1.6.0 compiled the Leonardo target with Arduino AVR Boards 1.8.8
and USB Host Shield Library 2.0 1.7.0. A clean local clone using a new
isolated dependency installation produced the same application HEX.

| Measurement | Result |
| --- | --- |
| Application Flash | 19,802 of 28,672 bytes |
| Static SRAM | 1,272 of 2,560 bytes |
| Native verification | 5,100 checks, 6,000 deterministic fuzz iterations |
| Native sanitizers | AddressSanitizer and UndefinedBehaviorSanitizer passed |
| Static review | clang-tidy 18.1.8 analyzer checks passed on the portable core |
| Formatting | clang-format 18.1.8 check passed |

The firmware HEX SHA-256 is
`41c35995385edb013619e678df2c5010ece59375645d79db9c7a1a1ca88e1600`.
These checks ran locally.

## Physical MSI GM08 test

Test setup on 2026-12-04: Arduino Leonardo running 0.1.0, MAX3421E USB
Host Shield, MSI GM08 (`0db0:0d08`), and Windows 10 build 19045. Flash
readback matched the application image. The bootloader and EEPROM matched
the pre-install capture byte for byte.

Windows enumerated the Leonardo as `2341:8036` with CDC and a HID mouse.
The live HID descriptor reconstructed from Windows advertised eight button
bits, signed 16-bit X/Y, vertical wheel and Consumer AC Pan.

| Physical check | Result |
| --- | --- |
| Movement | Windows Raw Input recorded 18,771 motion reports in the first test window. |
| Left, right, middle | Windows recorded 24, 8 and 6 presses respectively, with 38 releases. |
| Vertical scroll, mouse stationary | Windows recorded 9 up and 48 down events without X/Y movement in the first window. |
| Movement plus vertical scroll | Windows recorded 11 packets containing both movement and wheel input in the first window. |
| Thumb buttons | Windows recorded one press of each thumb button during the five-minute test. |
| Unplug and reconnect mouse at the shield | Manual test confirmed movement and scrolling resumed after reconnecting the mouse. |
| Unplug and reconnect Leonardo at the PC | Manual test confirmed movement and scrolling after reconnecting the Leonardo. Windows also recorded USB enumeration after the programming reset. |
| Five-minute observation | COM7 remained present in 593 serial-port snapshots over 300.05 seconds. Windows recorded 46,007 movement reports, 43 wheel-up events, 48 wheel-down events, and input until 299.582 seconds into the capture. |

Raw Input counts describe events received by Windows. Physical input
latency, horizontal scrolling, boot fallback and other mice remain
untested on hardware. Native tests cover packet order and releasing a held
button on detach.

## Rollback

The known-good GM08 application and EEPROM were preserved before upload
outside Git. AVRDUDE dry-run verified the 28,672-byte application region
and the 1,024-byte EEPROM after an emulated erase and restore. Caterina
handles page erase on the board. The Leonardo continued running 0.1.0 after
testing. See [upload and rollback](upload-and-rollback.md).
