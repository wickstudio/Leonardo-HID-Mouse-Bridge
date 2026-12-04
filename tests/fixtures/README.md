# Fixtures

`gm08-windows-report.hex` contains the 79-byte report descriptor reconstructed
by HIDAPI from Windows preparsed data for a directly connected MSI GM08
(`0db0:0d08`, HID interface 0, mouse application). It describes the input
layout Windows observed. Reconstruction can reorder descriptor items, so it
does not establish the original USB control transfer bytes.

The input packet bytes and the remaining descriptors in the native test
source are synthetic. The prior GM08 hardware qualification recorded
Windows mouse events and counts without collecting raw USB input packets.
No private firmware image, machine identifier, or captured user input is
part of the fixtures.
