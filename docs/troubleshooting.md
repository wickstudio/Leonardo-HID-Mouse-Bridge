# Troubleshooting

## Pointer or scrolling absent

- Test the same mouse directly on the computer first. Exercise movement,
  buttons and both wheel directions separately.
- Recheck the shield's USB-A connection, ICSP seating and VBUS configuration.
  Reconnect the mouse to the shield after the Leonardo finishes USB startup.
- Confirm the sketch on the Leonardo. The upstream HIDBoot parser only
  forwards boot mouse reports, which omit the wheel.
- Verify in the operating system that the connected USB interface is the
  Arduino device and that mouse events are arriving. A composite receiver may
  include keyboard and vendor interfaces that the bridge does not use.
- For a descriptor rejection, record the HID Report Descriptor, interface
  number, device model and expected event. Remove USB serial numbers,
  unrelated input captures and private device data from issue attachments.

Build with `python scripts/build.py --diagnostics --output build/diagnostics`
to enable nonblocking, best-effort CDC messages. A separate upload is needed
before those messages are available. Serial Monitor at 115200 can display
input interface selection, report descriptor rejection and boot fallback.
Release builds keep diagnostics off and do not accept USB input commands.

## Disconnect or stuck button

Disconnect the mouse from the shield. The bridge clears pending input and
attempts a neutral report while the Leonardo USB connection is available.
If the mouse can be reproduced, report the exact detach sequence, power
source and whether the PC was suspended or reconnecting.
