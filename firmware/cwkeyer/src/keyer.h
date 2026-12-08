// The keyer itself: straight key, Iambic A/B and bug.
//
// No Arduino dependency, so it can be tested on the PC. step() runs in the
// timer interrupt (every 50 us) and receives the debounced paddles.
//
// Timing is scheduled from `until_`, not from `now`: an element starts exactly
// where the previous one ended, so the 50 us granularity of the timer does not
// accumulate. The reported edge time is therefore the scheduled one, not the
// observed one.
//
// Iambic A and B differ only when a squeeze is released: B then still sends the
// opposite element, A does not. Both have the memory for a short tap on the
// opposite paddle.
#pragma once
#include <stdint.h>
#include "protocol.h"

struct KeyerConfig {
    uint8_t mode = proto::MODE_IAMBIC_B;
    uint8_t wpm = 20;
    uint8_t weight = 50;
    uint8_t flags = proto::FLAG_SIDETONE;
    uint16_t tone_hz = 650;
    uint8_t volume = 60;

    void clamp() {
        if (mode > proto::MODE_BUG) mode = proto::MODE_IAMBIC_B;
        if (wpm < proto::WPM_MIN) wpm = proto::WPM_MIN;
        if (wpm > proto::WPM_MAX) wpm = proto::WPM_MAX;
        if (weight < proto::WEIGHT_MIN) weight = proto::WEIGHT_MIN;
        if (weight > proto::WEIGHT_MAX) weight = proto::WEIGHT_MAX;
        if (tone_hz < proto::TONE_MIN) tone_hz = proto::TONE_MIN;
        if (tone_hz > proto::TONE_MAX) tone_hz = proto::TONE_MAX;
        if (volume > proto::VOLUME_MAX) volume = proto::VOLUME_MAX;
    }
};

class Keyer {
public:
    // Result of one step: whether the key is down, and - if it has just
    // changed - at what time.
    struct Step {
        bool key;
        bool changed;
        uint32_t at_us;
    };

    Step step(uint32_t now, bool dit, bool dah, const KeyerConfig &cfg) {
        const bool before = key_;
        uint32_t at = now;
        switch (cfg.mode) {
        case proto::MODE_STRAIGHT:
            phase_ = IDLE;
            key_ = dit || dah;
            break;
        case proto::MODE_BUG:
            if (phase_ == IDLE && (dah || manual_)) {
                manual_ = dah;      // dah paddle acts as a straight key
                key_ = dah;
                break;
            }
            at = automatic(now, dit, false, cfg);
            break;
        default:
            at = automatic(now, dit, dah, cfg);
            break;
        }
        return Step{key_, key_ != before, at};
    }

    bool key() const { return key_; }

private:
    enum Phase : uint8_t { IDLE, MARK, SPACE };
    enum Element : uint8_t { NONE, DIT, DAH };

    Phase phase_ = IDLE;
    Element last_ = NONE;
    uint32_t until_ = 0;
    bool key_ = false;
    bool manual_ = false;
    bool dit_mem_ = false;
    bool dah_mem_ = false;
    bool squeezed_ = false;

    static bool reached(uint32_t now, uint32_t until) {
        return (int32_t)(now - until) >= 0;
    }

    static uint32_t dit_us(const KeyerConfig &cfg) { return 1200000UL / cfg.wpm; }

    static uint32_t mark_us(Element e, const KeyerConfig &cfg) {
        const uint32_t dit = dit_us(cfg);
        const int32_t extra = (int32_t)(dit * cfg.weight / 50) - (int32_t)dit;
        return (uint32_t)((int32_t)(e == DAH ? 3 * dit : dit) + extra);
    }

    static uint32_t space_us(const KeyerConfig &cfg) {
        const uint32_t dit = dit_us(cfg);
        return 2 * dit - dit * cfg.weight / 50;
    }

    // Returns the time of an edge in this step (otherwise `now`).
    uint32_t automatic(uint32_t now, bool dit, bool dah, const KeyerConfig &cfg) {
        if (phase_ != IDLE) {
            if (dit && dah) squeezed_ = true;
            if (dit && last_ == DAH) dit_mem_ = true;
            if (dah && last_ == DIT) dah_mem_ = true;
        }
        if (phase_ == MARK && reached(now, until_)) {
            const uint32_t at = until_;
            phase_ = SPACE;
            key_ = false;
            until_ += space_us(cfg);
            return at;
        }
        // Do not restart an element that is already running (without this, every
        // step restarted the element and it never ended).
        if (phase_ == MARK) return now;
        if (phase_ == SPACE && !reached(now, until_)) return now;

        bool want_dit = dit || dit_mem_;
        bool want_dah = dah || dah_mem_;
        if (cfg.mode == proto::MODE_IAMBIC_A && squeezed_) {
            // Iambic A after a squeeze: only what is still pressed now.
            want_dit = dit;
            want_dah = dah;
        }
        dit_mem_ = dah_mem_ = squeezed_ = false;

        Element next = NONE;
        if (want_dit && want_dah) next = (last_ == DIT) ? DAH : DIT;
        else if (want_dit) next = DIT;
        else if (want_dah) next = DAH;

        if (next == NONE) {
            phase_ = IDLE;
            return now;
        }
        const uint32_t start = (phase_ == SPACE) ? until_ : now;
        phase_ = MARK;
        last_ = next;
        key_ = true;
        until_ = start + mark_us(next, cfg);
        return start;
    }
};
