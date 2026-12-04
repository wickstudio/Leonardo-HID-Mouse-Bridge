#include "UsbMouseOutput.h"
#include "OutputReport.h"

namespace bridge {
namespace {
constexpr uint8_t reportDescriptorType = 0x22;
constexpr uint8_t getReport = 1;
constexpr uint8_t getIdle = 2;
constexpr uint8_t setIdle = 10;

} // namespace

UsbMouseOutput::UsbMouseOutput()
    : PluggableUSBModule(1, 1, endpointType), endpointType{EP_TYPE_INTERRUPT_IN} {
    registered = PluggableUSB().plug(this);
}

bool UsbMouseOutput::ready() const {
    return registered && USBDevice.configured() && !USBDevice.isSuspended();
}

int UsbMouseOutput::getInterface(uint8_t* interfaceCount) {
    ++*interfaceCount;
    const uint8_t descriptor[] = {9,
                                  4,
                                  pluggedInterface,
                                  0,
                                  1,
                                  3,
                                  0,
                                  0,
                                  0,
                                  9,
                                  0x21,
                                  0x11,
                                  0x01,
                                  0,
                                  1,
                                  reportDescriptorType,
                                  sizeof(outputReportDescriptor),
                                  0,
                                  7,
                                  5,
                                  static_cast<uint8_t>(0x80 | pluggedEndpoint),
                                  3,
                                  USB_EP_SIZE,
                                  0,
                                  1};
    return USB_SendControl(0, descriptor, sizeof(descriptor));
}

int UsbMouseOutput::getDescriptor(USBSetup& request) {
    if (request.bmRequestType != REQUEST_DEVICETOHOST_STANDARD_INTERFACE ||
        request.wIndex != pluggedInterface || request.wValueH != reportDescriptorType ||
        request.wValueL)
        return 0;
    return USB_SendControl(TRANSFER_PGM, outputReportDescriptor, sizeof(outputReportDescriptor));
}

bool UsbMouseOutput::setup(USBSetup& request) {
    if (request.wIndex != pluggedInterface || request.wValueL)
        return false;
    if (request.bmRequestType == REQUEST_DEVICETOHOST_CLASS_INTERFACE) {
        if (request.bRequest == getIdle && request.wValueH == 0) {
            const uint8_t rate = idle;
            return USB_SendControl(0, &rate, sizeof(rate)) >= 0;
        }
        if (request.bRequest == getReport && request.wValueH == 1) {
            Output output;
            output.buttons = lastButtons;
            uint8_t report[outputReportSize];
            encodeOutput(output, report);
            return USB_SendControl(0, report, sizeof(report)) >= 0;
        }
    }
    if (request.bmRequestType == REQUEST_HOSTTODEVICE_CLASS_INTERFACE &&
        request.bRequest == setIdle && !request.wLength) {
        idle = request.wValueH;
        return true;
    }
    return false;
}

bool UsbMouseOutput::send(const Output& output) {
    // This interface owns the endpoint. Only submit a whole report if its
    // FIFO has room, so normal endpoint backpressure does not stall polling.
    if (!ready() || USB_SendSpace(pluggedEndpoint) < outputReportSize)
        return false;
    uint8_t report[outputReportSize];
    encodeOutput(output, report);
    if (USB_Send(pluggedEndpoint | TRANSFER_RELEASE, report, sizeof(report)) != sizeof(report))
        return false;
    lastSend = millis();
    lastButtons = output.buttons;
    return true;
}

void UsbMouseOutput::service(MouseQueue& queue) {
    Output output;
    if (queue.peek(output)) {
        if (send(output))
            queue.sent(output);
        return;
    }
    const uint8_t rate = idle;
    if (rate && millis() - lastSend >= uint16_t{rate} * 4u) {
        output.buttons = queue.lastButtons();
        send(output);
    }
}
} // namespace bridge
