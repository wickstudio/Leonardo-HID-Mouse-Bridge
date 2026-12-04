#include "HidReports.h"

namespace bridge {
namespace {
constexpr uint8_t nullState = 0x80;
constexpr uint8_t noLayout = 0xff;
constexpr uint32_t mouse = 0x00010002;
constexpr uint32_t x = 0x00010030;
constexpr uint32_t y = 0x00010031;
constexpr uint32_t wheel = 0x00010038;
constexpr uint32_t pan = 0x000c0238;
constexpr uint32_t button1 = 0x00090001;

int32_t signedValue(uint32_t value, uint8_t width) {
    const uint32_t sign = uint32_t{1} << (width - 1);
    if (!(value & sign))
        return static_cast<int32_t>(value);
    const uint32_t mask = UINT32_MAX >> (32 - width);
    return -1 - static_cast<int32_t>((~value) & mask);
}

uint32_t bitsAt(const uint8_t* payload, uint16_t offset, uint8_t width) {
    uint32_t value = 0;
    uint8_t shift = 0;
    while (shift < width) {
        const uint8_t skip = offset % 8;
        const uint8_t available = 8 - skip;
        const uint8_t remaining = width - shift;
        const uint8_t take = remaining < available ? remaining : available;
        const uint8_t mask = (uint16_t{1} << take) - 1;
        const uint8_t part = (payload[offset / 8] >> skip) & mask;
        value |= uint32_t{part} << shift;
        offset += take;
        shift += take;
    }
    return value;
}

uint8_t controlFor(uint32_t usage, bool relative) {
    if (relative) {
        if (usage == x)
            return xAxis;
        if (usage == y)
            return yAxis;
        if (usage == wheel)
            return verticalWheel;
        if (usage == pan)
            return horizontalWheel;
    } else if (usage >= button1 && usage < button1 + buttonCount) {
        return firstButton + (usage - button1);
    }
    return fieldCount;
}
} // namespace

void Catalog::clear() {
    layoutCount = 0;
    rangeCount = 0;
}

bool Catalog::appendBootMouse(ReportMap& map) {
    if (layoutCount == maxLayouts || maxRanges - rangeCount < 2)
        return false;
    const uint8_t buttons = rangeCount++;
    ranges[buttons] = {0, 1};
    const uint8_t axes = rangeCount++;
    ranges[axes] = {-128, 127};

    map.first = layoutCount;
    map.count = 1;
    map.numbered = false;
    Layout& layout = layouts[layoutCount++];
    layout = Layout{};
    layout.inputBits = 24;
    for (uint8_t i = 0; i < 3; ++i)
        layout.fields[firstButton + i] = {i, 1, buttons};
    layout.fields[xAxis] = {8, 8, axes};
    layout.fields[yAxis] = {16, 8, axes};
    return true;
}

Decode Catalog::decode(const ReportMap& map, const uint8_t* report, size_t length,
                       Input& input) const {
    if (!map.count || map.first > layoutCount || map.count > layoutCount - map.first)
        return Decode::ignored;
    if (!length)
        return Decode::malformed;

    const uint8_t id = map.numbered ? *report++ : 0;
    if (map.numbered)
        --length;
    for (uint8_t i = 0; i < map.count; ++i) {
        const Layout& layout = layouts[map.first + i];
        if (layout.id != id)
            continue;
        if (length < (layout.inputBits + 7u) / 8u)
            return Decode::malformed;

        Input result;
        for (uint8_t control = 0; control < fieldCount; ++control) {
            const Field& field = layout.fields[control];
            const uint8_t width = field.width & ~nullState;
            if (!width)
                continue;
            const Range& range = ranges[field.range];
            const uint32_t raw = bitsAt(report, field.offset, width);
            if (range.minimum >= 0 && raw > INT32_MAX) {
                if (field.width & nullState)
                    continue;
                return Decode::malformed;
            }
            const int32_t value =
                range.minimum < 0 ? signedValue(raw, width) : static_cast<int32_t>(raw);
            if (value < range.minimum || value > range.maximum) {
                if (field.width & nullState)
                    continue;
                return Decode::malformed;
            }
            switch (control) {
            case xAxis:
                result.motion.x = value;
                break;
            case yAxis:
                result.motion.y = value;
                break;
            case verticalWheel:
                result.motion.wheel = value;
                break;
            case horizontalWheel:
                result.motion.pan = value;
                break;
            default:
                const uint8_t bit = 1u << (control - firstButton);
                result.buttonMask |= bit;
                if (value)
                    result.buttons |= bit;
                break;
            }
        }
        input = result;
        return Decode::valid;
    }
    return Decode::ignored;
}

DescriptorParser::DescriptorParser(Catalog& catalog, uint8_t packetBytes)
    : catalog(catalog), firstLayout(catalog.layoutCount), firstRange(catalog.rangeCount),
      packetBytes(packetBytes) {
    if (!packetBytes || packetBytes > maxPacketBytes)
        fail(DescriptorStatus::limit);
}

void DescriptorParser::fail(DescriptorStatus reason) {
    if (status == DescriptorStatus::ready)
        status = reason;
}

void DescriptorParser::consume(const uint8_t* data, size_t size) {
    if (finished || status != DescriptorStatus::ready)
        return;
    if (size > static_cast<size_t>(maxDescriptorBytes - bytesRead)) {
        fail(DescriptorStatus::limit);
        return;
    }
    bytesRead += size;
    for (size_t i = 0; i < size && status == DescriptorStatus::ready; ++i) {
        const uint8_t byte = data[i];
        if (!itemSize) {
            if (byte == 0xfe) {
                fail(DescriptorStatus::unsupported);
                break;
            }
            prefix = byte;
            itemSize = (prefix & 3) == 3 ? 4 : (prefix & 3);
            itemBytes = 0;
            value = 0;
            if (!itemSize)
                item(prefix & 0xfc, 0, 0);
        } else {
            value |= uint32_t{byte} << (8 * itemBytes++);
            if (itemBytes == itemSize) {
                item(prefix & 0xfc, itemSize, value);
                itemSize = 0;
            }
        }
    }
}

uint32_t DescriptorParser::usageAt(uint16_t index) const {
    for (uint8_t i = 0; i < usageCount; ++i) {
        const UsageSpan& span = usages[i];
        const uint32_t distance = span.last - span.first;
        if (index <= distance)
            return span.first + index;
        index -= distance + 1;
    }
    return usageCount ? usages[usageCount - 1].last : 0;
}

void DescriptorParser::clearLocal() {
    usageCount = 0;
    rangeOpen = false;
}

DescriptorParser::Cursor* DescriptorParser::cursorFor(uint8_t id) {
    for (uint8_t i = 0; i < cursorCount; ++i) {
        if (cursors[i].id == id)
            return &cursors[i];
    }
    if (cursorCount == maxReportIds)
        return nullptr;
    Cursor& cursor = cursors[cursorCount++];
    cursor = {0, id, noLayout};
    return &cursor;
}

uint8_t DescriptorParser::rangeFor(int32_t minimum, int32_t maximum) {
    for (uint8_t i = 0; i < catalog.rangeCount; ++i) {
        if (catalog.ranges[i].minimum == minimum && catalog.ranges[i].maximum == maximum)
            return i;
    }
    if (catalog.rangeCount == maxRanges)
        return maxRanges;
    const uint8_t index = catalog.rangeCount++;
    catalog.ranges[index] = {minimum, maximum};
    return index;
}

void DescriptorParser::input(uint32_t flags) {
    if (!depth || !global.size || !global.count) {
        fail(DescriptorStatus::malformed);
        return;
    }
    Cursor* cursor = cursorFor(global.id);
    if (!cursor) {
        fail(DescriptorStatus::limit);
        return;
    }
    const uint32_t bits = uint32_t{global.size} * global.count;
    if (bits + cursor->bits > uint16_t{maxPacketBytes} * 8u) {
        fail(DescriptorStatus::limit);
        return;
    }

    if ((collectionMouse & 1u) && (flags & 3u) == 2u) {
        for (uint16_t i = 0; i < global.count; ++i) {
            const uint8_t control = controlFor(usageAt(i), flags & 4u);
            if (control == fieldCount)
                continue;
            if (global.size > 32 || !global.maximumWidth ||
                (global.minimum >= 0 && global.maximum > INT32_MAX)) {
                fail(DescriptorStatus::unsupported);
                return;
            }
            const int32_t maximum = global.minimum < 0
                                        ? signedValue(global.maximum, global.maximumWidth)
                                        : static_cast<int32_t>(global.maximum);
            const uint8_t width = global.size;
            const uint8_t valueBits = global.minimum < 0 ? width - 1 : width;
            const uint32_t unsignedMax =
                valueBits == 32 ? UINT32_MAX : (uint32_t{1} << valueBits) - 1;
            const int32_t minimum = global.minimum < 0 ? -1 - static_cast<int32_t>(unsignedMax) : 0;
            if (global.minimum < minimum || maximum < global.minimum ||
                (maximum >= 0 && static_cast<uint32_t>(maximum) > unsignedMax)) {
                fail(DescriptorStatus::malformed);
                return;
            }
            if (cursor->layout == noLayout) {
                if (catalog.layoutCount == maxLayouts) {
                    fail(DescriptorStatus::limit);
                    return;
                }
                cursor->layout = catalog.layoutCount++;
                catalog.layouts[cursor->layout] = Layout{};
                catalog.layouts[cursor->layout].id = global.id;
            }
            Field& field = catalog.layouts[cursor->layout].fields[control];
            if (field.width) {
                fail(DescriptorStatus::unsupported);
                return;
            }
            const uint8_t range = rangeFor(global.minimum, maximum);
            if (range == maxRanges) {
                fail(DescriptorStatus::limit);
                return;
            }
            field = {static_cast<uint16_t>(cursor->bits + i * global.size),
                     static_cast<uint8_t>(width | (flags & 0x40u ? nullState : 0)), range};
        }
    }
    cursor->bits += bits;
}

void DescriptorParser::item(uint8_t tag, uint8_t size, uint32_t value) {
    const bool mainItem = (tag & 0x0cu) == 0;
    if (mainItem && rangeOpen) {
        fail(DescriptorStatus::malformed);
        return;
    }
    switch (tag) {
    case 0x04: // Usage Page
        if (!size || value > UINT16_MAX)
            fail(DescriptorStatus::malformed);
        else
            global.page = value;
        break;
    case 0x14: // Logical Minimum
        if (!size)
            fail(DescriptorStatus::malformed);
        else
            global.minimum = signedValue(value, size * 8);
        break;
    case 0x24: // Logical Maximum
        global.maximum = value;
        global.maximumWidth = size * 8;
        break;
    case 0x74: // Report Size
    case 0x94: // Report Count
        if (!value || value > uint16_t{maxPacketBytes} * 8u)
            fail(DescriptorStatus::limit);
        else if (tag == 0x74)
            global.size = value;
        else
            global.count = value;
        break;
    case 0x84: // Report ID
        if (size != 1 || !value)
            fail(DescriptorStatus::malformed);
        else {
            global.id = value;
            numbered = true;
        }
        break;
    case 0xa4: // Push
        if (size)
            fail(DescriptorStatus::malformed);
        else if (globalDepth == maxGlobalStack)
            fail(DescriptorStatus::limit);
        else
            stack[globalDepth++] = global;
        break;
    case 0xb4: // Pop
        if (size || !globalDepth)
            fail(DescriptorStatus::malformed);
        else
            global = stack[--globalDepth];
        break;
    case 0x08:   // Usage
    case 0x18:   // Usage Minimum
    case 0x28: { // Usage Maximum
        const uint32_t usage = size == 4 ? value : (uint32_t{global.page} << 16) | value;
        if (!size)
            fail(DescriptorStatus::malformed);
        else if (tag == 0x28) {
            if (!rangeOpen || usage < usages[usageCount - 1].first)
                fail(DescriptorStatus::malformed);
            else {
                usages[usageCount - 1].last = usage;
                rangeOpen = false;
            }
        } else if (rangeOpen)
            fail(DescriptorStatus::malformed);
        else if (usageCount == maxUsages)
            fail(DescriptorStatus::limit);
        else {
            usages[usageCount++] = {usage, usage};
            rangeOpen = tag == 0x18;
        }
        break;
    }
    case 0xa8: // Alternative local usages are ambiguous for this decoder.
        fail(DescriptorStatus::unsupported);
        break;
    case 0xa0: { // Nested physical Pointer collections inherit their application.
        if (size != 1)
            fail(DescriptorStatus::malformed);
        else if (depth == maxCollections)
            fail(DescriptorStatus::limit);
        else {
            const bool isMouse = value == 1 ? usageAt(0) == mouse : (collectionMouse & 1u);
            collectionMouse = (collectionMouse << 1) | isMouse;
            ++depth;
        }
        break;
    }
    case 0xc0: // End Collection
        if (size || !depth)
            fail(DescriptorStatus::malformed);
        else {
            --depth;
            collectionMouse >>= 1;
        }
        break;
    case 0x80: // Input
        if (!size)
            fail(DescriptorStatus::malformed);
        else
            input(value);
        break;
    default:
        // Output and Feature have separate bit streams. Reserved Main items may
        // carry layout semantics that cannot safely be inferred.
        if (mainItem && tag != 0x90 && tag != 0xb0)
            fail(DescriptorStatus::unsupported);
        break;
    }
    if (mainItem)
        clearLocal();
}

void DescriptorParser::cancel() {
    if (finished)
        return;
    catalog.layoutCount = firstLayout;
    catalog.rangeCount = firstRange;
    finished = true;
}

DescriptorStatus DescriptorParser::finish(ReportMap& map) {
    if (finished)
        return DescriptorStatus::malformed;
    map = ReportMap{};
    if (!bytesRead || itemSize || depth || globalDepth || rangeOpen)
        fail(DescriptorStatus::malformed);
    for (uint8_t i = 0; i < cursorCount; ++i) {
        const Cursor& cursor = cursors[i];
        if (numbered && cursor.id == 0)
            fail(DescriptorStatus::malformed);
        if (cursor.layout == noLayout)
            continue;
        if ((cursor.bits + 7u) / 8u + numbered > packetBytes)
            fail(DescriptorStatus::limit);
        catalog.layouts[cursor.layout].inputBits = cursor.bits;
    }
    if (catalog.layoutCount == firstLayout)
        fail(DescriptorStatus::noMouse);
    if (status != DescriptorStatus::ready) {
        cancel();
        return status;
    }
    finished = true;
    map.first = firstLayout;
    map.count = catalog.layoutCount - firstLayout;
    map.numbered = numbered;
    return status;
}
} // namespace bridge
