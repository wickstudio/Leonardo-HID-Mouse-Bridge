#pragma once
#include "MouseQueue.h"
#include <Arduino.h>
#include <PluggableUSB.h>

namespace bridge {
class UsbMouseOutput : public PluggableUSBModule {
  public:
    UsbMouseOutput();
    bool ready() const;
    void service(MouseQueue& queue);

  protected:
    bool setup(USBSetup& request) override;
    int getInterface(uint8_t* interfaceCount) override;
    int getDescriptor(USBSetup& request) override;

  private:
    bool send(const Output& output);

    uint8_t endpointType[1];
    uint32_t lastSend = 0;
    volatile uint8_t lastButtons = 0;
    volatile uint8_t idle = 0;
    bool registered = false;
};
} // namespace bridge
