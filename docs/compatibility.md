# Compatibility

| Device or fixture | Status | Evidence |
| --- | --- | --- |
| MSI GM08 `0db0:0d08` on Leonardo and MAX3421E | Hardware-verified on preceding GM08 firmware | Windows recorded movement, all three standard buttons and independent vertical scrolling. Movement and wheel input resumed after reconnecting the mouse. |
| MSI GM08 on Windows 10, generic firmware 0.1.0 | Hardware-verified | Windows recorded motion, all five mouse buttons and vertical scroll with and without movement. Manual tests confirmed both reconnect paths. See [verification](verification.md). |
| MSI GM08 report descriptor | Fixture-tested | Report descriptor reconstructed from live Windows HID data. Synthetic input packets exercise its five buttons, signed wheel and 16-bit axes. |
| Boot, wheel-less, numbered, unaligned and composite mouse layouts | Fixture-tested | Synthetic descriptors and configuration records, including mouse interfaces with nonzero interface numbers. |
| Generic wired relative HID mouse | Expected compatible | Standard Mouse Application within the decoder and USB transport limits. Physical verification is pending. |
| Standard HID mouse interface on a USB receiver | Expected compatible | Only standard HID input on the default alternate setting is eligible. Receiver pairing and vendor interfaces are outside scope. |
| Logitech, Razer, SteelSeries, Corsair, HyperX and Glorious models | Untested | Brand names are compatibility targets. No blanket model or receiver claims are made. |
| Nonstandard gaming layouts and high-DPI mice | Untested | Wider relative fields are fixture-tested. An individual mouse must expose an eligible standard layout. |
| Bluetooth-only mice, proprietary-only reports, hubs and absolute digitizers | Unsupported | No Bluetooth stack, vendor protocol, hub enumeration or absolute pointer translation is supplied. |

The earlier baseline and 0.1.0 were verified separately. Recorded Windows
events for the earlier fixed GM08 baseline included 46 up and 29 down wheel
events without motion, with 28 left, 21 right and two middle press events
during the test window. Raw USB input reports were not collected.
