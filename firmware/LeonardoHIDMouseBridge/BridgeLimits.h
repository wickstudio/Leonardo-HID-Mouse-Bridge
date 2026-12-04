#pragma once
#include <stdint.h>

namespace bridge {
constexpr uint8_t maxPacketBytes = 64;
constexpr uint16_t maxConfigBytes = 1024;
constexpr uint16_t maxDescriptorBytes = 1024;
constexpr uint8_t maxConfigurations = 4;
constexpr uint8_t maxCandidates = 8;
constexpr uint8_t maxInterfaces = 4;
constexpr uint8_t maxLayouts = 12;
constexpr uint8_t maxRanges = 12;
constexpr uint8_t maxReportIds = 24;
constexpr uint8_t buttonCount = 8;
constexpr uint8_t maxCollections = 16;
constexpr uint8_t maxGlobalStack = 4;
constexpr uint8_t maxUsages = 16;
constexpr uint8_t queueCapacity = 8;
#ifndef BRIDGE_DIAGNOSTICS
#define BRIDGE_DIAGNOSTICS 0
#endif
} // namespace bridge
