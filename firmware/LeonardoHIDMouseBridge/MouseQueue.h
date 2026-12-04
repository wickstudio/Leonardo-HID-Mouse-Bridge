#pragma once
#include "HidReports.h"

namespace bridge {
struct Output {
    int16_t x = 0;
    int16_t y = 0;
    int8_t wheel = 0;
    int8_t pan = 0;
    uint8_t buttons = 0;
};

class MouseQueue {
  public:
    bool canAccept() const {
        return count < queueCapacity;
    }
    bool push(const Motion& motion, uint8_t buttons);
    void reset();
    bool peek(Output& output) const;
    void sent(const Output& output);
    uint8_t lastButtons() const {
        return reportedButtons;
    }

  private:
    struct Entry {
        Motion motion;
        uint8_t buttons;
    };

    Entry storage[queueCapacity]{};
    uint8_t head = 0;
    uint8_t count = 0;
    uint8_t reportedButtons = 0;
};
} // namespace bridge
