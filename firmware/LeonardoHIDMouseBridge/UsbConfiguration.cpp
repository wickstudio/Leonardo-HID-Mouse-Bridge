#include "UsbConfiguration.h"

namespace bridge {
namespace {
constexpr uint8_t configurationDescriptor = 2;
constexpr uint8_t interfaceDescriptor = 4;
constexpr uint8_t endpointDescriptor = 5;
constexpr uint8_t hidDescriptor = 0x21;
constexpr uint8_t hidReportDescriptor = 0x22;
constexpr uint8_t hidClass = 3;
} // namespace

void UsbConfiguration::consume(const uint8_t* bytes, size_t length) {
    if (!valid || length > static_cast<size_t>(maxConfigBytes - total)) {
        valid = false;
        return;
    }

    for (size_t i = 0; i < length && valid; ++i) {
        const uint8_t byte = bytes[i];
        ++total;
        if (!used) {
            if (byte < 2) {
                valid = false;
                break;
            }
            recordLength = byte;
            reportDescriptors = 0;
            reportBytes = 0;
        }
        if (used < sizeof(prefix))
            prefix[used] = byte;
        if (used >= 6 && prefix[1] == hidDescriptor && inHid) {
            switch ((used - 6) % 3) {
            case 0:
                subordinateType = byte;
                break;
            case 1:
                subordinateLow = byte;
                break;
            case 2:
                if (subordinateType == hidReportDescriptor) {
                    ++reportDescriptors;
                    reportBytes = subordinateLow | (uint16_t{byte} << 8);
                }
                break;
            }
        }
        if (++used == recordLength) {
            record();
            used = 0;
        }
    }
}

void UsbConfiguration::keepCurrent() {
    if (inHid && current.endpoint && (current.reportBytes || current.bootMouse) &&
        candidateCount < maxCandidates)
        candidates[candidateCount++] = current;
}

void UsbConfiguration::record() {
    if (!configuration && prefix[1] != configurationDescriptor) {
        valid = false;
        return;
    }
    switch (prefix[1]) {
    case configurationDescriptor:
        if (configuration || recordLength < 9 || total != recordLength || !prefix[5]) {
            valid = false;
            return;
        }
        announced = prefix[2] | (uint16_t{prefix[3]} << 8);
        configuration = prefix[5];
        break;
    case interfaceDescriptor:
        keepCurrent();
        current = InterfaceCandidate{};
        if (recordLength < 9) {
            valid = false;
            return;
        }
        inHid = prefix[5] == hidClass && prefix[3] == 0;
        current.number = prefix[2];
        current.bootMouse = prefix[6] == 1 && prefix[7] == 2;
        break;
    case hidDescriptor:
        if (!inHid)
            break;
        if (recordLength < 9 || recordLength != 6u + 3u * prefix[5] || reportDescriptors != 1) {
            valid = false;
            return;
        }
        current.reportBytes = reportBytes;
        break;
    case endpointDescriptor:
        if (!inHid)
            break;
        if (recordLength < 7) {
            valid = false;
            return;
        }
        if ((prefix[2] & 0xf0) != 0x80 || !(prefix[2] & 0x0f) || (prefix[3] & 3) != 3 || !prefix[6])
            break;
        if (current.endpoint || !prefix[4] || prefix[4] > maxPacketBytes || prefix[5]) {
            // One full-speed or low-speed interrupt IN pipe per HID interface.
            inHid = false;
            break;
        }
        current.endpoint = prefix[2] & 0x0f;
        current.packetBytes = prefix[4];
        current.interval = prefix[6];
        break;
    default:
        break;
    }
}

bool UsbConfiguration::finish(uint16_t expectedLength) {
    if (!valid || used || !configuration || total != expectedLength || total != announced)
        return false;
    keepCurrent();
    inHid = false;
    return true;
}
} // namespace bridge
