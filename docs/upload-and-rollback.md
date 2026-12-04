# Upload and rollback

Building and packaging are host-only operations. Upload is a separate
operation that changes the application Flash.

1. Save an application-only Intel HEX for the exact working device, a raw
   EEPROM dump and SHA-256 checksums outside the repository. Validate the
   backup against a readback. The Leonardo application range is
   `0x0000–0x6FFF`, and the Caterina bootloader starts at `0x7000`.
2. Confirm the connected board and its port using the isolated Arduino CLI
   configuration. Close the serial monitor and disconnect other boards.
3. Install only after confirming the compatibility impact. The bridge uses
   the Leonardo's own USB VID/PID, exposes CDC, and accepts no serial input
   control commands.

```sh
arduino-cli --config-file build/arduino/arduino-cli.json board list
arduino-cli --config-file build/arduino/arduino-cli.json upload \
  --fqbn arduino:avr:leonardo --port <verified-port> --verify \
  --input-file build/firmware/LeonardoHIDMouseBridge.ino.hex
```

In Arduino IDE, select the same stock board and verified USB port, then
choose Upload. The board can change its port briefly as Caterina enters
bootloader mode.

After upload, verify movement, supported buttons, both wheel directions
with the mouse stationary, simultaneous motion and rapid scrolling, mouse
reconnect, Leonardo reconnect, and an extended session. Verify that a
button held during a mouse unplug is released. Record observations for the
exact device, OS and build. Use [compatibility.md](compatibility.md) to
label fixture and physical results.

## Restore a known-good board

Verify the private backup hashes again. In Caterina bootloader mode, use
AVRDUDE's `avr109` programmer with the actual bootloader port and the
application-only image. `-D -A` uses Caterina's page writes without an
up-front chip erase and keeps trailing bytes from the Intel HEX. Enable
verification, and read back Flash and EEPROM. Restore EEPROM separately
only if it differs and the original values are intended. Keep the full
Flash dump as an archival copy. Avoid chip erase, fuse writes, and any
write into the bootloader area during application restoration.

The user's device-specific rollback commands and private firmware images
are provided separately from the open-source repository.
