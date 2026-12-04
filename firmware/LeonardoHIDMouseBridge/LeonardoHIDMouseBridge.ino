#include "MouseHost.h"
#include "UsbMouseOutput.h"
#include <SPI.h>

namespace {
USB usb;
bridge::MouseQueue queue;
bridge::MouseHost mouse(usb, queue);
bridge::UsbMouseOutput output;
bool shieldReady;
uint32_t lastShieldAttempt;

void startShield() {
    lastShieldAttempt = millis();
    shieldReady = usb.Init() == 0;
#if BRIDGE_DIAGNOSTICS
    if (Serial)
        Serial.println(shieldReady ? F("shield ready") : F("shield init failed"));
#endif
}
} // namespace

void setup() {
#if BRIDGE_DIAGNOSTICS
    Serial.begin(115200);
#endif
    startShield();
}

void loop() {
    if (!shieldReady) {
        if (millis() - lastShieldAttempt >= 1000)
            startShield();
        return;
    }
    const bool pcReady = output.ready();
    mouse.setOutputReady(pcReady);
    usb.Task();
    if (pcReady)
        output.service(queue);
}
