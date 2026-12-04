#pragma once
#include "BridgeLimits.h"
#include <stddef.h>
#include <stdint.h>

namespace bridge {
struct InterfaceCandidate {
    uint16_t reportBytes = 0;
    uint8_t number = 0;
    uint8_t endpoint = 0;
    uint8_t packetBytes = 0;
    uint8_t interval = 0;
    bool bootMouse = false;
};

class UsbConfiguration {
  public:
    void consume(const uint8_t* bytes, size_t length);
    bool finish(uint16_t expectedLength);
    uint8_t value() const {
        return configuration;
    }
    uint8_t count() const {
        return candidateCount;
    }
    const InterfaceCandidate& candidate(uint8_t index) const {
        return candidates[index];
    }

  private:
    void record();
    void keepCurrent();

    InterfaceCandidate candidates[maxCandidates];
    InterfaceCandidate current;
    uint8_t prefix[9]{};
    uint16_t total = 0;
    uint16_t reportBytes = 0;
    uint16_t announced = 0;
    uint8_t recordLength = 0;
    uint8_t used = 0;
    uint8_t candidateCount = 0;
    uint8_t configuration = 0;
    uint8_t subordinateType = 0;
    uint8_t subordinateLow = 0;
    uint8_t reportDescriptors = 0;
    bool inHid = false;
    bool valid = true;
};
} // namespace bridge
