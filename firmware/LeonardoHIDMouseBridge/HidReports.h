#pragma once
#include "BridgeLimits.h"
#include <stddef.h>
#include <stdint.h>

namespace bridge {
struct Motion {
    int32_t x = 0;
    int32_t y = 0;
    int32_t wheel = 0;
    int32_t pan = 0;
};

struct Input {
    Motion motion;
    uint8_t buttons = 0;
    uint8_t buttonMask = 0;
};

enum class Decode : uint8_t { ignored, malformed, valid };
enum class DescriptorStatus : uint8_t { ready, noMouse, malformed, limit, unsupported };

enum Control : uint8_t { xAxis, yAxis, verticalWheel, horizontalWheel, firstButton };
constexpr uint8_t fieldCount = firstButton + buttonCount;

struct Field {
    uint16_t offset;
    uint8_t width;
    uint8_t range;
};

struct Range {
    int32_t minimum;
    int32_t maximum;
};

struct Layout {
    Field fields[fieldCount];
    uint16_t inputBits;
    uint8_t id;
};

struct ReportMap {
    uint8_t first = 0;
    uint8_t count = 0;
    bool numbered = false;
};

class Catalog {
  public:
    void clear();
    bool appendBootMouse(ReportMap& map);
    Decode decode(const ReportMap& map, const uint8_t* report, size_t length, Input& input) const;

  private:
    friend class DescriptorParser;
    Layout layouts[maxLayouts]{};
    Range ranges[maxRanges]{};
    uint8_t layoutCount = 0;
    uint8_t rangeCount = 0;
};

class DescriptorParser {
  public:
    DescriptorParser(Catalog& catalog, uint8_t packetBytes);
    void consume(const uint8_t* data, size_t size);
    DescriptorStatus finish(ReportMap& map);
    void cancel();

  private:
    struct Global {
        uint16_t page = 0;
        uint16_t size = 0;
        uint16_t count = 0;
        int32_t minimum = 0;
        uint32_t maximum = 0;
        uint8_t maximumWidth = 0;
        uint8_t id = 0;
    };

    struct UsageSpan {
        uint32_t first;
        uint32_t last;
    };

    struct Cursor {
        uint16_t bits;
        uint8_t id;
        uint8_t layout;
    };

    void item(uint8_t tag, uint8_t size, uint32_t value);
    void input(uint32_t flags);
    void clearLocal();
    uint32_t usageAt(uint16_t index) const;
    uint8_t rangeFor(int32_t minimum, int32_t maximum);
    Cursor* cursorFor(uint8_t id);
    void fail(DescriptorStatus reason);

    Catalog& catalog;
    Global global;
    Global stack[maxGlobalStack];
    UsageSpan usages[maxUsages];
    Cursor cursors[maxReportIds];
    const uint8_t firstLayout;
    const uint8_t firstRange;
    const uint8_t packetBytes;
    uint32_t value = 0;
    uint16_t collectionMouse = 0;
    uint16_t bytesRead = 0;
    uint8_t prefix = 0;
    uint8_t itemSize = 0;
    uint8_t itemBytes = 0;
    uint8_t depth = 0;
    uint8_t globalDepth = 0;
    uint8_t usageCount = 0;
    uint8_t cursorCount = 0;
    bool rangeOpen = false;
    bool numbered = false;
    bool finished = false;
    DescriptorStatus status = DescriptorStatus::ready;
};
} // namespace bridge
