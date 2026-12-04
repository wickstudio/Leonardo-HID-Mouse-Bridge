# HID report parsing

A USB HID report describes field positions through report size, report count
and the sequence of Input items. Field offsets are measured in bits within
each report ID. A leading report ID byte selects a layout and contributes no
bits to its payload. Output and Feature items have independent layouts.
Constant, array and unrelated Input items consume space without producing
mouse events.

The scanner tracks global usage page, report size/count, report ID and logical
bounds, including Push and Pop. Local usages and usage ranges apply to the
next Main item. A Mouse Application on the Generic Desktop page selects its
controls, including controls nested in a Pointer Physical collection.
Relative X, Y, Wheel and Consumer AC Pan and absolute Button usages 1–8 are
mapped. Invalid or ambiguous duplicate controls reject the interface. Unrelated
applications in a composite descriptor still advance input offsets for their
own report IDs.

Incoming reports are validated against the selected layout and declared
logical range before their decoded state is accepted. Relative fields follow
the descriptor's sign convention and can start at arbitrary bit offsets. A
field carrying an out-of-range value is rejected unless the descriptor
declares a null state. Buttons omitted by a report retain their previous
interface state. Buttons from different interfaces are ORed.

| Bound | Value |
| --- | --- |
| Configurations and candidate HID interfaces | 4 configurations, 8 candidates per configuration |
| Runtime mouse interfaces | 4 |
| Descriptor size | 1,024 bytes for both USB configuration and HID report descriptors |
| Input packet | One interrupt packet, up to 64 bytes including any report ID |
| Report layout pool | 12 decoded layouts and 12 logical ranges per attached device |
| Report IDs per descriptor | 24 input IDs including unrelated reports |
| Collection / global nesting | 16 collections, 4 saved global frames |
| Local usage entries | 16 scalar usages or ranges |
| Decoded field width | 1–32 bits with values in the signed 32-bit accumulator range |

Descriptors that exceed a limit are rejected. Long items and Local Delimiter
are unsupported. The bridge accepts relative mouse axes and variable buttons.
It excludes absolute pointer digitizers and vendor-defined input semantics.
A boot fallback uses the standardized three-byte packet only after selecting
Boot Protocol on a declared boot mouse.
