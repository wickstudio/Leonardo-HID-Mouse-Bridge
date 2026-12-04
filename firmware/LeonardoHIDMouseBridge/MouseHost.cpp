#include "MouseHost.h"
#include <usbhid.h>

namespace bridge {
namespace {
// Control transfers can split a descriptor item across endpoint packets.
template <class Parser> class DescriptorStream : public USBReadParser {
  public:
    DescriptorStream(Parser& parser, uint16_t total) : parser(parser), total(total) {}

    void Parse(uint16_t length, const uint8_t* data, const uint16_t& offset) override {
        if (offset != consumed || length > total - consumed) {
            consistent = false;
            return;
        }
        if (!consistent)
            return;
        parser.consume(data, length);
        consumed += length;
    }

    bool complete() const {
        return consistent && consumed == total;
    }

  private:
    Parser& parser;
    uint16_t total;
    uint16_t consumed = 0;
    bool consistent = true;
};

uint8_t chunkSize(uint16_t length) {
    return length < maxPacketBytes ? length : maxPacketBytes;
}
} // namespace

MouseHost::MouseHost(USB& usb, MouseQueue& output) : usb(usb), output(output) {
    usb.RegisterDeviceClass(this);
}

uint8_t MouseHost::assignAddress(uint8_t port, bool lowSpeed) {
    auto& pool = usb.GetAddressPool();
    UsbDevice* defaultDevice = pool.GetUsbDevicePtr(0);
    if (!defaultDevice || !defaultDevice->epinfo)
        return USB_ERROR_ADDRESS_NOT_FOUND_IN_POOL;

    endpoints[0] = EpInfo{};
    endpoints[0].maxPktSize = 8;
    endpoints[0].bmNakPower = USB_NAK_MAX_POWER;
    EpInfo* defaultEndpoints = defaultDevice->epinfo;
    const bool previousSpeed = defaultDevice->lowspeed;
    defaultDevice->epinfo = endpoints;
    defaultDevice->lowspeed = lowSpeed;

    uint8_t header[8]{};
    uint8_t status = usb.getDevDescr(0, 0, sizeof(header), header);
    uint8_t packetBytes = header[7];
    if (!status &&
        (header[0] != 18 || header[1] != USB_DESCRIPTOR_DEVICE ||
         (packetBytes != 8 && packetBytes != 16 && packetBytes != 32 && packetBytes != 64))) {
        status = USB_DEV_CONFIG_ERROR_DEVICE_NOT_SUPPORTED;
    }
    if (!status) {
        address = pool.AllocAddress(0, false, port);
        if (!address)
            status = USB_ERROR_OUT_OF_ADDRESS_SPACE_IN_POOL;
    }
    if (!status) {
        endpoints[0].maxPktSize = packetBytes;
        status = usb.setAddr(0, 0, address);
    }
    defaultDevice->epinfo = defaultEndpoints;
    defaultDevice->lowspeed = previousSpeed;
    if (status)
        return status;

    UsbDevice* assigned = pool.GetUsbDevicePtr(address);
    if (!assigned)
        return USB_ERROR_ADDRESS_NOT_FOUND_IN_POOL;
    assigned->lowspeed = lowSpeed;
    return usb.setEpInfoEntry(address, 1, endpoints);
}

uint8_t MouseHost::selectProtocol(uint8_t interfaceNumber, uint8_t protocol) {
    return usb.ctrlReq(address, 0, bmREQ_HID_OUT, HID_REQUEST_SET_PROTOCOL, protocol, 0,
                       interfaceNumber, 0, 0, nullptr, nullptr);
}

bool MouseHost::mapInterface(const InterfaceCandidate& candidate, ReportMap& map) {
    bool tryBoot = !candidate.reportBytes;
    if (candidate.reportBytes && candidate.reportBytes <= maxDescriptorBytes) {
        DescriptorParser parser(catalog, candidate.packetBytes);
        DescriptorStream<DescriptorParser> stream(parser, candidate.reportBytes);
        uint8_t buffer[maxPacketBytes];
        const uint8_t status =
            usb.ctrlReq(address, 0, bmREQ_HID_REPORT, USB_REQUEST_GET_DESCRIPTOR, 0,
                        HID_DESCRIPTOR_REPORT, candidate.number, candidate.reportBytes,
                        chunkSize(candidate.reportBytes), buffer, &stream);
        if (!status && stream.complete()) {
            // Restore report protocol before accepting the decoded layout.
            if (candidate.bootMouse && selectProtocol(candidate.number, HID_RPT_PROTOCOL)) {
                parser.cancel();
                return false;
            }
            const DescriptorStatus result = parser.finish(map);
            if (result == DescriptorStatus::ready)
                return true;
            trace(F("descriptor rejected"), static_cast<uint8_t>(result));
            return false;
        }
        parser.cancel();
        tryBoot = status == hrSTALL;
        trace(F("descriptor transfer"), status);
    }
    if (!tryBoot || !candidate.bootMouse || candidate.packetBytes < 3 ||
        selectProtocol(candidate.number, USB_HID_BOOT_PROTOCOL))
        return false;
    const bool mapped = catalog.appendBootMouse(map);
    if (mapped)
        trace(F("boot interface"), candidate.number);
    return mapped;
}

uint8_t MouseHost::configure() {
    uint8_t device[18]{};
    uint8_t status = usb.getDevDescr(address, 0, sizeof(device), device);
    if (status)
        return status;

    for (uint8_t i = 0; i < device[17] && i < maxConfigurations; ++i) {
        uint8_t header[9]{};
        status = usb.getConfDescr(address, 0, sizeof(header), i, header);
        if (status)
            return status;
        const uint16_t length = header[2] | (uint16_t{header[3]} << 8);
        if (header[0] != 9 || header[1] != USB_DESCRIPTOR_CONFIGURATION ||
            length < sizeof(header) || length > maxConfigBytes)
            continue;

        UsbConfiguration configuration;
        DescriptorStream<UsbConfiguration> stream(configuration, length);
        uint8_t buffer[maxPacketBytes];
        status = usb.ctrlReq(address, 0, bmREQ_GET_DESCR, USB_REQUEST_GET_DESCRIPTOR, i,
                             USB_DESCRIPTOR_CONFIGURATION, 0, length, chunkSize(length), buffer,
                             &stream);
        if (status)
            return status;
        if (!stream.complete() || !configuration.finish(length) || !configuration.count())
            continue;

        status = usb.setConf(address, 0, configuration.value());
        if (status)
            return status;
        for (uint8_t n = 0; n < configuration.count() && interfaceCount < maxInterfaces; ++n) {
            const InterfaceCandidate& candidate = configuration.candidate(n);
            bool duplicate = false;
            for (uint8_t ep = 1; ep <= interfaceCount; ++ep) {
                if (endpoints[ep].epAddr == candidate.endpoint)
                    duplicate = true;
            }
            if (duplicate)
                continue;
            Interface& interface = interfaces[interfaceCount];
            interface = Interface{};
            if (!mapInterface(candidate, interface.map))
                continue;

            interface.interval = candidate.interval;
            interface.nextPoll = millis();
            EpInfo& endpoint = endpoints[++interfaceCount];
            endpoint = EpInfo{};
            endpoint.epAddr = candidate.endpoint;
            endpoint.maxPktSize = candidate.packetBytes;
            endpoint.bmNakPower = USB_NAK_NOWAIT;
            trace(F("mouse interface"), candidate.number);
        }
        if (interfaceCount)
            return usb.setEpInfoEntry(address, interfaceCount + 1, endpoints);

        status = usb.setConf(address, 0, 0);
        if (status)
            return status;
    }
    // Retain the acquired address until detach. Sending a second SET_ADDRESS
    // to address zero for this already-addressed device would fail.
    trace(F("no usable mouse interface"), 0);
    return 0;
}

uint8_t MouseHost::Init(uint8_t parent, uint8_t port, bool lowSpeed) {
    if (parent)
        return USB_DEV_CONFIG_ERROR_DEVICE_NOT_SUPPORTED;
    if (address)
        return USB_ERROR_CLASS_INSTANCE_ALREADY_IN_USE;
    catalog.clear();
    interfaceCount = 0;
    nextInterface = 0;

    uint8_t status = assignAddress(port, lowSpeed);
    if (!status)
        status = configure();
    if (status)
        Release();
    return status;
}

uint8_t MouseHost::Release() {
    if (address)
        usb.GetAddressPool().FreeAddress(address);
    address = 0;
    interfaceCount = 0;
    nextInterface = 0;
    catalog.clear();
    output.reset();
    return 0;
}

void MouseHost::setOutputReady(bool ready) {
    if (outputReady && !ready) {
        output.reset();
        for (uint8_t i = 0; i < interfaceCount; ++i)
            interfaces[i].buttons = 0;
    }
    outputReady = ready;
}

void MouseHost::process(Interface& interface, const uint8_t* data, uint16_t length) {
    if (!outputReady)
        return;
    Input input;
    const Decode result = catalog.decode(interface.map, data, length, input);
    if (result != Decode::valid) {
        if (result == Decode::malformed)
            trace(F("invalid input report"), 0);
        return;
    }
    interface.buttons = (interface.buttons & ~input.buttonMask) | input.buttons;
    uint8_t buttons = 0;
    for (uint8_t i = 0; i < interfaceCount; ++i)
        buttons |= interfaces[i].buttons;
    output.push(input.motion, buttons);
}

uint8_t MouseHost::Poll() {
    // The Host Shield stack invokes Poll once before dispatching its detach
    // state. No endpoint transfer is needed outside the running state.
    if (usb.getUsbTaskState() != USB_STATE_RUNNING || !interfaceCount)
        return 0;
    uint8_t packet[maxPacketBytes];
    const uint32_t now = millis();
    for (uint8_t visited = 0; visited < interfaceCount; ++visited) {
        if (outputReady && !output.canAccept())
            break;
        const uint8_t i = nextInterface;
        if (++nextInterface == interfaceCount)
            nextInterface = 0;
        Interface& interface = interfaces[i];
        if (static_cast<int32_t>(now - interface.nextPoll) < 0)
            continue;
        interface.nextPoll = now + interface.interval;
        const EpInfo& endpoint = endpoints[i + 1];
        uint16_t length = endpoint.maxPktSize;
        const uint8_t status = usb.inTransfer(address, endpoint.epAddr, &length, packet);
        if (!status && length && length <= endpoint.maxPktSize)
            process(interface, packet, length);
    }
    return 0;
}

void MouseHost::trace(const __FlashStringHelper* event, uint8_t detail) {
#if BRIDGE_DIAGNOSTICS
    if (Serial && Serial.availableForWrite() >= 48) {
        Serial.print(event);
        Serial.print(' ');
        Serial.println(detail);
    }
#else
    (void)event;
    (void)detail;
#endif
}
} // namespace bridge
