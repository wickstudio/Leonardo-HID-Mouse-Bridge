# 0.1.0

- Device-independent USB HID mouse discovery and runtime descriptor parsing.
- Relative axes, vertical wheel, AC Pan, and an eight-button output report.
- Per-interface polling, bounded output, and disconnect cleanup.
- Descriptor fixtures, deterministic fuzzing, native sanitizers, and an
  isolated AVR build.
- Local packaging with application-range checks, build metadata, hashes and
  corresponding source for the linked firmware.

Hardware tested with an MSI GM08 on Windows 10, including mouse and Leonardo
reconnection and a five-minute run. See [verification](verification.md) and
[compatibility](compatibility.md).
