# Architecture

| Module | Responsibility |
| --- | --- |
| `MouseHost` | Arduino shield adapter. Assigns the USB address, discovers HID interfaces, configures protocols, and polls interrupt IN endpoints. |
| `UsbConfiguration` | Streams the USB descriptor tree and records eligible alternate-zero HID interfaces without buffering a full configuration. |
| `HidReports` | Streams report descriptors into fixed-size maps and decodes complete packets against them. |
| `MouseQueue` | Preserves input order, clears pending input on detach, and splits large deltas into output reports. |
| `UsbMouseOutput` and `OutputReport` | Own the Leonardo HID interface and endpoint, its report descriptor, and encoding. |
| `BridgeLimits` | Central bounds and the opt-in diagnostic build flag. |

The USB Host Shield Library supplies MAX3421E transactions and USB bus state
management. The custom device class examines the first four configurations.
A configuration parser records up to eight candidate HID interfaces. The bridge
selects the first configuration with at least one usable mouse interface,
keeps up to four mouse interfaces and polls them independently at their
interrupt intervals. The interface number is retained as a full byte.
Each selected interface uses one interrupt IN endpoint. A receiver can
expose keyboard, consumer, vendor and mouse reports on the same device.
Only decoded controls inside a Desktop Mouse Application are forwarded.

The host requests the Report Descriptor length advertised by the HID
class descriptor and processes it incrementally. See
[HID report parsing](hid-report-parsing.md). The output interface uses
16-bit relative X/Y, 8-bit relative vertical/horizontal wheels and eight
button bits. It uses the Leonardo core's USB CDC and identity. Its
report-only HID interface has a different descriptor from the earlier
stock Arduino Mouse library output.

There are eight ordered pending samples. When the FIFO is full the bridge
defers polling additional input rather than replacing a button transition.
The output attempts at most one pending report per loop, checks endpoint
space before submitting, and consumes a queued report only after the core
accepts it. Motion outside the output field range is split across reports.
Disconnect or PC suspend discards stale queued samples. A neutral report
releases previously reported buttons when the PC endpoint is usable again.
Extreme deltas or upstream device buffering may increase delay or lose
events before they enter this queue. OS cursor acceleration is outside
firmware control.

## Engineering baseline

The hardware-qualified GM08 build selected USB ID 0db0:0d08 and interface
zero, decoded that device's descriptor, and forwarded three buttons and
vertical wheel through Arduino Mouse. The original device firmware and the
working GM08 image are separately archived. Version 0.1.0 discovers interfaces from their descriptors and queues
movement samples in arrival order. The new PC-facing report was tested
on the same GM08 setup. See [verification](verification.md).

## Resource budget

Arduino Leonardo has 28,672 application Flash bytes and 2,560 SRAM bytes.
The firmware allocates no heap memory in the bridge modules. The build
script prints measured Flash and static SRAM, and the release bundle's
`build.json` records them for its exact build. Static SRAM excludes stack
usage. Peak stack usage, event-to-event latency and sustained report rate
are unmeasured on the generic firmware.

USB control requests can still wait inside the upstream host library during
enumeration or a bus error. Optional diagnostic messages use USB CDC and are
off in release builds. CDC exposes no command parser.
