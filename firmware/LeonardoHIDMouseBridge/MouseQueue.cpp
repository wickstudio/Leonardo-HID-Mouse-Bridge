#include "MouseQueue.h"

namespace bridge {
namespace {
bool moving(const Motion& motion) {
    return motion.x || motion.y || motion.wheel || motion.pan;
}

int32_t limited(int32_t value, int32_t bound) {
    if (value > bound)
        return bound;
    if (value < -bound)
        return -bound;
    return value;
}
} // namespace

bool MouseQueue::push(const Motion& motion, uint8_t buttons) {
    const uint8_t previous =
        count ? storage[(head + count - 1) % queueCapacity].buttons : reportedButtons;
    if (!moving(motion) && buttons == previous)
        return true;
    if (!canAccept())
        return false;
    storage[(head + count++) % queueCapacity] = {motion, buttons};
    return true;
}

void MouseQueue::reset() {
    head = 0;
    count = 0;
    push(Motion{}, 0);
}

bool MouseQueue::peek(Output& output) const {
    if (!count)
        return false;
    const Entry& entry = storage[head];
    output = Output{};
    output.x = limited(entry.motion.x, 32767);
    output.y = limited(entry.motion.y, 32767);
    output.wheel = limited(entry.motion.wheel, 127);
    output.pan = limited(entry.motion.pan, 127);
    output.buttons = entry.buttons;
    return true;
}

void MouseQueue::sent(const Output& output) {
    if (!count)
        return;
    Entry& entry = storage[head];
    entry.motion.x -= output.x;
    entry.motion.y -= output.y;
    entry.motion.wheel -= output.wheel;
    entry.motion.pan -= output.pan;
    reportedButtons = output.buttons;
    if (!moving(entry.motion)) {
        head = (head + 1) % queueCapacity;
        --count;
    }
}
} // namespace bridge
