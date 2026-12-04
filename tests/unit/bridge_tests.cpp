#include "HidReports.h"
#include "MouseQueue.h"
#include "OutputReport.h"
#include "UsbConfiguration.h"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <vector>

using namespace bridge;

namespace {
unsigned checks = 0;

void check(bool condition, const char* expression, int line) {
    ++checks;
    if (!condition) {
        std::cerr << "Line " << line << ": " << expression << '\n';
        std::exit(1);
    }
}

#define CHECK(expression) check(static_cast<bool>(expression), #expression, __LINE__)

std::vector<uint8_t> hexFixture(const char* path) {
    std::ifstream file(path);
    std::string hex;
    CHECK(file >> hex);
    CHECK(hex.size() == 158);
    std::vector<uint8_t> data;
    for (size_t i = 0; i < hex.size(); i += 2)
        data.push_back(static_cast<uint8_t>(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return data;
}

DescriptorStatus parse(Catalog& catalog, ReportMap& map, const std::vector<uint8_t>& bytes,
                       uint8_t packetBytes = 64, size_t chunk = 1) {
    DescriptorParser parser(catalog, packetBytes);
    for (size_t i = 0; i < bytes.size();) {
        const size_t length = bytes.size() - i < chunk ? bytes.size() - i : chunk;
        parser.consume(bytes.data() + i, length);
        i += length;
    }
    return parser.finish(map);
}

std::vector<uint8_t> standardMouse(bool withWheel) {
    std::vector<uint8_t> bytes{0x05, 1, 0x09, 2, 0xa1, 1, 0x09, 1,    0xa1, 0,   0x05, 9, 0x19, 1,
                               0x29, 3, 0x15, 0, 0x25, 1, 0x75, 1,    0x95, 3,   0x81, 2, 0x75, 5,
                               0x95, 1, 0x81, 3, 0x05, 1, 0x09, 0x30, 0x09, 0x31};
    if (withWheel)
        bytes.insert(bytes.end(), {0x09, 0x38});
    bytes.insert(bytes.end(), {0x15, 0x81, 0x25, 0x7f, 0x75, 8, 0x95,
                               static_cast<uint8_t>(withWheel ? 3 : 2), 0x81, 6, 0xc0, 0xc0});
    return bytes;
}

void simpleReports() {
    Catalog catalog;
    ReportMap map;
    Input input;
    CHECK(parse(catalog, map, standardMouse(false), 3) == DescriptorStatus::ready);
    const uint8_t noWheel[]{0x05, 0xff, 0x7f};
    CHECK(catalog.decode(map, noWheel, sizeof(noWheel), input) == Decode::valid);
    CHECK(input.buttons == 5 && input.buttonMask == 7 && input.motion.x == -1 &&
          input.motion.y == 127 && input.motion.wheel == 0);
    CHECK(catalog.decode(map, noWheel, 2, input) == Decode::malformed && input.motion.x == -1);
    CHECK(catalog.decode(map, noWheel, 0, input) == Decode::malformed);

    catalog.clear();
    const auto descriptor = standardMouse(true);
    CHECK(parse(catalog, map, descriptor, 3) == DescriptorStatus::limit);
    CHECK(parse(catalog, map, descriptor, 4, 64) == DescriptorStatus::ready);
    const uint8_t wheelUp[]{0, 0, 0, 5};
    const uint8_t wheelDown[]{0, 0, 0, 0xfb};
    CHECK(catalog.decode(map, wheelUp, sizeof(wheelUp), input) == Decode::valid);
    CHECK(input.motion.x == 0 && input.motion.y == 0 && input.motion.wheel == 5);
    CHECK(catalog.decode(map, wheelDown, sizeof(wheelDown), input) == Decode::valid);
    CHECK(input.motion.wheel == -5);

    ReportMap boot;
    CHECK(catalog.appendBootMouse(boot));
    const uint8_t bootInput[]{2, 0x80, 7, 0xff};
    CHECK(catalog.decode(boot, bootInput, sizeof(bootInput), input) == Decode::valid);
    CHECK(input.buttons == 2 && input.motion.x == -128 && input.motion.y == 7 &&
          input.motion.wheel == 0);
    std::cout << "Standard and boot mouse, both wheel directions, wheel-less input\n";
}

void capturedGm08(const std::vector<uint8_t>& gm08) {
    Catalog catalog;
    ReportMap map;
    CHECK(parse(catalog, map, gm08, 8, 7) == DescriptorStatus::ready);
    const uint8_t packet[]{0x15, 0x55, 0x8f, 0x81, 0x80, 1, 0, 0xff};
    Input input;
    CHECK(catalog.decode(map, packet, sizeof(packet), input) == Decode::valid);
    CHECK(input.buttons == 0x15 && input.buttonMask == 0x1f && input.motion.x == 384 &&
          input.motion.y == -256 && input.motion.wheel == -127);
    CHECK(catalog.decode(map, packet, sizeof(packet) - 1, input) == Decode::malformed);
    const uint8_t wheelOnly[]{0, 0x55, 0x8f, 7, 0, 0, 0, 0};
    CHECK(catalog.decode(map, wheelOnly, sizeof(wheelOnly), input) == Decode::valid);
    CHECK(!input.motion.x && !input.motion.y && input.motion.wheel == 7);
    std::cout << "MSI GM08 descriptor regression, five buttons, 16-bit axes, vendor padding\n";
}

void numberedAndComposite() {
    const std::vector<uint8_t> bytes{
        0x05, 1,    0x09, 6,    0xa1, 1,    0x85, 7,    0x75, 3,    0x95, 1,    0x81,
        3,    0xc0, // Offset shared with the mouse report
        0x05, 1,    0x09, 2,    0xa1, 1,    0x85, 7,    0x09, 0x38, 0x16, 0,    0xf8,
        0x26, 0xff, 7,    0x75, 12,   0x95, 1,    0x81, 6,    0x85, 9,    0x05, 9,
        0x19, 1,    0x29, 8,    0x15, 0,    0x25, 1,    0x75, 1,    0x95, 8,    0x81,
        2,    0x85, 10,   0x05, 1,    0x19, 0x30, 0x29, 0x31, 0x09, 0x38, 0x15, 0,
        0x26, 0xff, 0,    0x75, 8,    0x95, 3,    0x81, 6,    0xa4, 0x05, 0x0c, 0x0a,
        0x38, 0x02, 0x15, 0x81, 0x25, 0x7f, 0x95, 1,    0x81, 6,    0xb4, 0x85, 11,
        0x09, 0x30, 0x15, 0,    0x25, 3,    0x75, 8,    0x95, 1,    0x81, 0x46, 0xc0};
    Catalog catalog;
    ReportMap map;
    CHECK(parse(catalog, map, bytes, 8, 2) == DescriptorStatus::ready);
    CHECK(map.numbered && map.count == 4);
    Input input;
    const uint8_t up[]{7, 0x60, 0x09};
    const uint8_t down[]{7, 0xf8, 0x7f};
    const uint8_t buttons[]{9, 0xa5};
    const uint8_t unsignedWithPan[]{10, 0xe0, 0xff, 0x80, 0xfc};
    const uint8_t nullValue[]{11, 4};
    const uint8_t unknown[]{5, 0, 0};
    CHECK(catalog.decode(map, up, sizeof(up), input) == Decode::valid);
    CHECK(input.motion.wheel == 300 && !input.motion.x && !input.buttonMask);
    CHECK(catalog.decode(map, down, sizeof(down), input) == Decode::valid);
    CHECK(input.motion.wheel == -1);
    CHECK(catalog.decode(map, buttons, sizeof(buttons), input) == Decode::valid);
    CHECK(input.buttons == 0xa5 && input.buttonMask == 0xff && !input.motion.wheel);
    CHECK(catalog.decode(map, unsignedWithPan, sizeof(unsignedWithPan), input) == Decode::valid);
    CHECK(input.motion.x == 224 && input.motion.y == 255 && input.motion.wheel == 128 &&
          input.motion.pan == -4);
    CHECK(catalog.decode(map, nullValue, sizeof(nullValue), input) == Decode::valid);
    CHECK(input.motion.x == 0);
    CHECK(catalog.decode(map, unknown, sizeof(unknown), input) == Decode::ignored);
    CHECK(catalog.decode(map, up, 2, input) == Decode::malformed);
    std::cout
        << "Composite collections, numbered non-byte-aligned inputs, unsigned values and pan\n";
}

void boundaryCases() {
    Catalog catalog;
    ReportMap map;
    const auto valid = standardMouse(true);
    for (size_t cutoff = 0; cutoff < valid.size(); ++cutoff) {
        CHECK(parse(catalog, map, {valid.begin(), valid.begin() + cutoff}) !=
              DescriptorStatus::ready);
        CHECK(!map.count);
    }
    CHECK(parse(catalog, map, {0xfe, 2, 1, 0, 0}) == DescriptorStatus::unsupported);
    CHECK(parse(catalog, map, {0x85, 0}) == DescriptorStatus::malformed);
    CHECK(parse(catalog, map, {0xb4}) == DescriptorStatus::malformed);
    CHECK(parse(catalog, map, {0xa4, 0xa4, 0xa4, 0xa4, 0xa4}) == DescriptorStatus::limit);
    CHECK(parse(catalog, map, {0x77, 0xff, 0xff, 0xff, 0xff}) == DescriptorStatus::limit);
    CHECK(parse(catalog, map, {0x05, 1, 0x09, 6, 0xa1, 1, 0x75, 8, 0x95, 8, 0x81, 3, 0xc0}) ==
          DescriptorStatus::noMouse);
    std::vector<uint8_t> tooMany(maxDescriptorBytes + 1, 0);
    CHECK(parse(catalog, map, tooMany, 64, tooMany.size()) != DescriptorStatus::ready);
    for (uint8_t i = 0; i < maxLayouts; ++i)
        CHECK(parse(catalog, map, valid) == DescriptorStatus::ready);
    CHECK(parse(catalog, map, valid) == DescriptorStatus::limit);
    catalog.clear();
    CHECK(parse(catalog, map, valid) == DescriptorStatus::ready);
    const uint8_t packet[]{0, 0, 0, 0x80};
    Input result;
    result.motion.wheel = 9;
    CHECK(catalog.decode(map, packet, sizeof(packet), result) == Decode::malformed);
    CHECK(result.motion.wheel == 9);

    const std::vector<uint8_t> wide{0x05, 1,    0x09, 2,  0xa1, 1,    0x09, 0x30, 0x09,
                                    0x31, 0x17, 0,    0,  0,    0x80, 0x27, 0xff, 0xff,
                                    0xff, 0x7f, 0x75, 32, 0x95, 2,    0x81, 6,    0xc0};
    catalog.clear();
    CHECK(parse(catalog, map, wide) == DescriptorStatus::ready);
    const uint8_t extrema[]{0, 0, 0, 0x80, 0xff, 0xff, 0xff, 0x7f};
    CHECK(catalog.decode(map, extrema, sizeof(extrema), result) == Decode::valid);
    CHECK(result.motion.x == INT32_MIN && result.motion.y == INT32_MAX);
    std::cout << "Malformed and truncated inputs, signed extrema and catalog bounds\n";
}

void discovery() {
    // clang-format off
    std::vector<uint8_t> config{
        9, 2, 0, 0, 4, 2, 0, 0x80, 50,
        9, 4, 0, 0, 0, 0xff, 0, 0, 0, // Unrelated vendor interface
        9, 4, 2, 0, 1, 3, 1, 1, 0,
        9, 0x21, 0x11, 1, 0, 1, 0x22, 60, 0,
        7, 5, 0x83, 3, 8, 0, 10, // Keyboard candidate, rejected by HID parser
        9, 4, 11, 0, 1, 3, 1, 2, 0,
        12, 0x21, 0x11, 1, 0, 2, 0x23, 4, 0, 0x22, 79, 0,
        7, 5, 0x85, 3, 16, 0, 1,
        9, 4, 11, 1, 1, 3, 1, 2, 0, // Alternate setting is not selected
        9, 0x21, 0x11, 1, 0, 1, 0x22, 79, 0,
        7, 5, 0x86, 3, 16, 0, 1,
        9, 4, 42, 0, 1, 3, 0, 0, 0,
        9, 0x21, 0x11, 1, 0, 1, 0x22, 50, 0,
        7, 5, 0x87, 3, 16, 0, 2
    };
    // clang-format on
    config[2] = config.size();
    config[3] = config.size() >> 8;
    UsbConfiguration scan;
    for (const uint8_t byte : config)
        scan.consume(&byte, 1);
    CHECK(scan.finish(config.size()));
    CHECK(scan.value() == 2 && scan.count() == 3);
    CHECK(scan.candidate(0).number == 2 && !scan.candidate(0).bootMouse);
    CHECK(scan.candidate(1).number == 11 && scan.candidate(1).endpoint == 5 &&
          scan.candidate(1).bootMouse && scan.candidate(1).reportBytes == 79);
    CHECK(scan.candidate(2).number == 42 && scan.candidate(2).interval == 2);

    UsbConfiguration truncated;
    truncated.consume(config.data(), config.size() - 1);
    CHECK(!truncated.finish(config.size()));
    config[9] = 0;
    UsbConfiguration broken;
    broken.consume(config.data(), config.size());
    CHECK(!broken.finish(config.size()));
    std::cout << "USB configuration discovery, nonzero interfaces and unrelated endpoints\n";
}

void queueAndReconnect() {
    MouseQueue queue;
    Output packet;
    CHECK(!queue.peek(packet));
    Motion motion;
    motion.x = 70000;
    motion.y = -62000;
    motion.wheel = -300;
    motion.pan = 130;
    CHECK(queue.push(motion, 0x08));
    CHECK(queue.push(Motion{}, 0));
    CHECK(queue.peek(packet) && packet.x == 32767 && packet.wheel == -127 && packet.buttons == 8);
    Output pending;
    CHECK(queue.peek(pending) && pending.x == packet.x); // A failed USB send consumes nothing.
    Motion total;
    for (int i = 0; i < 3; ++i) {
        CHECK(queue.peek(packet) && packet.buttons == 8);
        total.x += packet.x;
        total.y += packet.y;
        total.wheel += packet.wheel;
        total.pan += packet.pan;
        queue.sent(packet);
    }
    CHECK(total.x == motion.x && total.y == motion.y && total.wheel == motion.wheel &&
          total.pan == motion.pan);
    CHECK(queue.peek(packet) && packet.buttons == 0);
    queue.sent(packet);
    CHECK(!queue.peek(packet));

    motion = Motion{};
    motion.wheel = 1;
    CHECK(queue.push(motion, 1));
    motion.wheel = -1;
    CHECK(queue.push(motion, 1));
    CHECK(queue.peek(packet) && packet.wheel == 1);
    queue.sent(packet);
    CHECK(queue.peek(packet) && packet.wheel == -1);
    queue.reset(); // Clear stale movement and release the sent button.
    CHECK(queue.peek(packet) && packet.buttons == 0 && !packet.wheel);
    queue.sent(packet);
    CHECK(!queue.peek(packet));

    for (uint8_t i = 0; i < queueCapacity; ++i)
        CHECK(queue.push(motion, i));
    CHECK(!queue.canAccept() && !queue.push(motion, 0x80));
    queue.reset();
    CHECK(!queue.peek(packet));
    CHECK(queue.push(motion, 0x80) && queue.peek(packet) && packet.buttons == 0x80);
    std::cout << "Output splitting, backpressure, ordered wheel events and reconnect release\n";
}

void outputEncoding() {
    Catalog catalog;
    ReportMap map;
    const std::vector<uint8_t> descriptor(outputReportDescriptor,
                                          outputReportDescriptor + sizeof(outputReportDescriptor));
    CHECK(parse(catalog, map, descriptor, outputReportSize) == DescriptorStatus::ready);
    Output outgoing;
    outgoing.x = -32767;
    outgoing.y = 32767;
    outgoing.wheel = -127;
    outgoing.pan = 127;
    outgoing.buttons = 0x9a;
    uint8_t packet[outputReportSize];
    encodeOutput(outgoing, packet);

    Input decoded;
    CHECK(catalog.decode(map, packet, sizeof(packet), decoded) == Decode::valid);
    CHECK(decoded.buttons == 0x9a && decoded.buttonMask == 0xff && decoded.motion.x == -32767 &&
          decoded.motion.y == 32767 && decoded.motion.wheel == -127 && decoded.motion.pan == 127);
    std::cout << "PC-side output descriptor and encoder round trip\n";
}
uint32_t randomBits(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void deterministicFuzz(const std::vector<uint8_t>& gm08) {
    uint32_t seed = 0x38a17f49;
    unsigned accepted = 0;
    for (unsigned round = 0; round < 6000; ++round) {
        std::vector<uint8_t> input;
        if (round & 1) {
            input = gm08;
            const unsigned changes = randomBits(seed) % 4;
            for (unsigned i = 0; i < changes; ++i) {
                const size_t offset = randomBits(seed) % input.size();
                input[offset] ^= static_cast<uint8_t>(randomBits(seed));
            }
        } else {
            input.resize(randomBits(seed) % 256);
            for (auto& byte : input)
                byte = randomBits(seed);
        }
        Catalog catalog;
        ReportMap map;
        const uint8_t packetSize = 1 + randomBits(seed) % maxPacketBytes;
        if (parse(catalog, map, input, packetSize, 1 + randomBits(seed) % 17) ==
            DescriptorStatus::ready) {
            ++accepted;
            std::vector<uint8_t> packet(randomBits(seed) % 70);
            for (auto& byte : packet)
                byte = randomBits(seed);
            Input output;
            catalog.decode(map, packet.data(), packet.size(), output);
        } else {
            CHECK(!map.count);
        }
        UsbConfiguration config;
        if (!input.empty())
            config.consume(input.data(), input.size());
        if (config.finish(input.size()))
            CHECK(config.count() <= maxCandidates);
    }
    CHECK(accepted > 100);
    std::cout << "6,000 deterministic descriptor fuzz iterations (" << accepted
              << " accepted descriptors fed to the report decoder)\n";
}
} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const auto gm08 = hexFixture(argv[1]);
    simpleReports();
    capturedGm08(gm08);
    numberedAndComposite();
    boundaryCases();
    discovery();
    queueAndReconnect();
    outputEncoding();
    deterministicFuzz(gm08);
    std::cout << checks << " checks passed\n";
}
