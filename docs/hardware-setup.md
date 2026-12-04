# Hardware setup

1. With power disconnected, fit a Leonardo-compatible MAX3421E shield and
   seat its ICSP connector. Check the shield maker's VBUS setting and pin
   assignments if using a breakout or clone.
2. Connect the USB mouse or its USB receiver to the shield's rectangular
   USB-A host port.
3. Use a data cable from the Leonardo's micro-USB device port to the computer.
   The operating system should enumerate a Leonardo CDC port and a HID mouse
   after a bridge sketch is running.
4. During initial testing, use a separate keyboard or pointing device
   attached to the computer so it remains usable if the shield enumerates
   no mouse.

Check the [shield hardware manual](https://chome.nerpa.tech/usb-host-shield-hardware-manual/)
for board variants and power selection. A mouse LED alone does not confirm a
successful USB configuration.
