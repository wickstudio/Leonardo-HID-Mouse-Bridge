#pragma once
#include "MouseQueue.h"
#include "UsbConfiguration.h"
#include <Usb.h>

namespace bridge {
class MouseHost : public USBDeviceConfig {
  public:
    MouseHost(USB& usb, MouseQueue& output);
    uint8_t Init(uint8_t parent, uint8_t port, bool lowSpeed) override;
    uint8_t Release() override;
    uint8_t Poll() override;
    uint8_t GetAddress() override {
        return address;
    }

    void setOutputReady(bool ready);

  private:
    struct Interface {
        ReportMap map;
        uint32_t nextPoll = 0;
        uint8_t interval = 0;
        uint8_t buttons = 0;
    };

    uint8_t assignAddress(uint8_t port, bool lowSpeed);
    uint8_t configure();
    uint8_t selectProtocol(uint8_t interfaceNumber, uint8_t protocol);
    bool mapInterface(const InterfaceCandidate& candidate, ReportMap& map);
    void process(Interface& interface, const uint8_t* data, uint16_t length);
    void trace(const __FlashStringHelper* event, uint8_t detail);

    USB& usb;
    MouseQueue& output;
    Catalog catalog;
    EpInfo endpoints[maxInterfaces + 1]{};
    Interface interfaces[maxInterfaces];
    uint8_t address = 0;
    uint8_t interfaceCount = 0;
    uint8_t nextInterface = 0;
    bool outputReady = false;
};
} // namespace bridge
