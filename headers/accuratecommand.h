#ifndef _ACCURATE_COMMAND_H_
#define _ACCURATE_COMMAND_H_

#include <stdint.h>

// Keeps short input states visible long enough for a 60 fps game to read them.
// Inspired by the behaviour described for RED FERRUM's "Accurate Command";
// this is an independent implementation, not their code.

// Boards may override these defaults in BoardConfig.h
#ifndef DEFAULT_ACCURATE_COMMAND_ENABLED
#define DEFAULT_ACCURATE_COMMAND_ENABLED false
#endif
#ifndef DEFAULT_ACCURATE_COMMAND_SCOPE
#define DEFAULT_ACCURATE_COMMAND_SCOPE 0
#endif

// Minimum press (ms) that counts as intentional
#ifndef DEFAULT_ACCURATE_COMMAND_THRESHOLD_MS
#define DEFAULT_ACCURATE_COMMAND_THRESHOLD_MS 9
#endif
// Minimum reported length of an intentional state, in 60 fps frames
#ifndef DEFAULT_ACCURATE_COMMAND_HOLD_FRAMES
#define DEFAULT_ACCURATE_COMMAND_HOLD_FRAMES 1
#endif

enum AccurateCommandScope : uint32_t {
    AC_SCOPE_DIRECTIONS = 0,
    AC_SCOPE_BUTTONS = 1,
    AC_SCOPE_BOTH = 2,
    AC_SCOPE_COUNT = 3,
};

class AccurateCommand {
public:
    // Call once per loop pass with the SOCD-cleaned dpad and the buttons.
    // In "both" scope they are held as one state so they stay in step.
    template <typename Buttons>
    void apply(uint8_t &dpad, Buttons &buttons, bool enabled, uint32_t scope,
               uint32_t thresholdMs, uint32_t holdFrames, uint64_t now) {
        thresholdUs = clamp(thresholdMs, 1, 16) * 1000;
        holdUs = (clamp(holdFrames, 1, 10) * 50000 + 2) / 3; // 1 frame = 16667 us
        const uint32_t active = !enabled ? AC_SCOPE_COUNT : scope % AC_SCOPE_COUNT;
        if (active != lastActive) { // toggled or scope changed: forget history
            raw = out = rawStart = outStart = outLasted = 0;
            lastActive = active;
        }
        if (!enabled) return;

        const bool useDpad = active != AC_SCOPE_BUTTONS;
        const bool useButtons = active != AC_SCOPE_DIRECTIONS;
        uint64_t in = 0;
        if (useDpad) in |= dpad;
        if (useButtons) in |= static_cast<uint64_t>(buttons) << 8;

        const uint64_t held = process(in, now);
        if (useDpad) dpad = static_cast<uint8_t>(held);
        if (useButtons) buttons = static_cast<Buttons>(held >> 8);
    }

private:
    static uint32_t clamp(uint32_t v, uint32_t lo, uint32_t hi) {
        return v < lo ? lo : v > hi ? hi : v;
    }

    // New states pass through at once unless an intentional one is still held
    uint64_t process(uint64_t in, uint64_t now) {
        if (in != raw) {
            if (raw == out && now - rawStart > outLasted)
                outLasted = now - rawStart;
            raw = in;
            rawStart = now;
        }
        if (in != out) {
            bool hold = outLasted >= thresholdUs &&
                        now - outStart < holdUs;
            if (!hold) {
                out = in;
                outStart = now;
                outLasted = 0;
            }
        }
        return out;
    }

    uint32_t lastActive = AC_SCOPE_COUNT;
    uint32_t thresholdUs = 0;
    uint32_t holdUs = 0;
    uint64_t raw = 0;
    uint64_t out = 0;
    uint64_t rawStart = 0;
    uint64_t outStart = 0;
    uint64_t outLasted = 0;
};

#endif
