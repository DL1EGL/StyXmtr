// CW keyer for the ESP32-S3 DevKitC-1 (StyXmtr).
//
// A timer interrupt every 50 us (20 kHz) does three things in a fixed order:
// read and debounce the paddles, advance the keyer by one step, output one
// sample of the sidetone. The sidetone is thus tied directly to the key - no
// buffers, no wire protocol, at most 50 us late.
//
// The edges travel through a ring buffer into loop(), and loop() sends them via
// USB to the PC (StyXmtr). Without a PC the keyer still works: as a practice
// oscillator with the last saved settings.
//
// Wiring (details in README.md):
//   GPIO4  dit paddle or straight key, to ground
//   GPIO5  dah paddle, to ground
//   GPIO6  sidetone, sigma-delta, via RC low-pass to the headphones
//   GPIO7  keying output, high = key down (for a transistor, optional)
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include "hal/sigmadelta_ll.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sd_struct.h"
#include "esp_timer.h"

#include "keyer.h"
#include "protocol.h"

namespace {

constexpr uint8_t FW_MAJOR = 0, FW_MINOR = 1;

constexpr int PIN_DIT = 4;
constexpr int PIN_DAH = 5;
constexpr int PIN_TONE = 6;
constexpr int PIN_KEY_OUT = 7;
constexpr uint8_t SD_CHANNEL = 0;

constexpr uint32_t TICK_US = 50;
constexpr uint32_t SAMPLE_RATE = 1000000 / TICK_US;
// Debouncing: the first edge counts immediately, after that the contact is
// deaf for 3 ms. This costs no latency, only the bounce spikes.
constexpr uint32_t DEBOUNCE_US = 3000;
// Soft sidetone edges against clicks: 4 ms sin^2.
constexpr int RAMP_SAMPLES = 80;

// --- State shared by the interrupt and loop() ----------------------------

KeyerConfig configs[2];
volatile uint8_t active_config = 0;

struct Edge {
    uint16_t seq;
    uint8_t state;
    uint32_t t_us;
};
constexpr uint8_t RING_SIZE = 64;  // power of two
Edge ring[RING_SIZE];
volatile uint8_t ring_head = 0;  // written only by the interrupt
volatile uint8_t ring_tail = 0;  // written only by loop()
volatile uint16_t edge_seq = 0;
volatile bool key_state = false;

// --- interrupt only ------------------------------------------------------

Keyer keyer;
DRAM_ATTR int8_t sine[256];
DRAM_ATTR uint8_t ramp[RAMP_SAMPLES + 1];
uint32_t phase = 0;
uint32_t phase_step = 0;
uint16_t phase_tone = 0;
int envelope = 0;

struct Contact {
    bool pressed = false;
    uint32_t quiet_until = 0;

    bool update(bool raw, uint32_t now) {
        if (raw != pressed && (int32_t)(now - quiet_until) >= 0) {
            pressed = raw;
            quiet_until = now + DEBOUNCE_US;
        }
        return pressed;
    }
};
Contact dit_contact, dah_contact;

void IRAM_ATTR on_tick() {
    const uint32_t now = (uint32_t)esp_timer_get_time();
    const KeyerConfig &cfg = configs[active_config];

    const uint32_t in = REG_READ(GPIO_IN_REG);
    bool dit = dit_contact.update(!(in & (1UL << PIN_DIT)), now);
    bool dah = dah_contact.update(!(in & (1UL << PIN_DAH)), now);
    if (cfg.flags & proto::FLAG_REVERSE) {
        const bool swap = dit;
        dit = dah;
        dah = swap;
    }

    const Keyer::Step s = keyer.step(now, dit, dah, cfg);
    if (s.changed) {
        if (s.key) REG_WRITE(GPIO_OUT_W1TS_REG, 1UL << PIN_KEY_OUT);
        else REG_WRITE(GPIO_OUT_W1TC_REG, 1UL << PIN_KEY_OUT);
        key_state = s.key;
        const uint8_t head = ring_head;
        const uint8_t next = (head + 1) & (RING_SIZE - 1);
        if (next != ring_tail) {  // full: the edge is lost, seq shows it
            ring[head] = Edge{edge_seq, (uint8_t)s.key, s.at_us};
            ring_head = next;
        }
        edge_seq = edge_seq + 1;
    }

    const bool sounding = s.key && (cfg.flags & proto::FLAG_SIDETONE);
    if (sounding && envelope < RAMP_SAMPLES) envelope++;
    else if (!sounding && envelope > 0) envelope--;
    int8_t out = 0;
    if (cfg.tone_hz != phase_tone) {
        // 64-bit division only on a new pitch, not 20000 times per second.
        phase_tone = cfg.tone_hz;
        phase_step = (uint32_t)(((uint64_t)phase_tone << 32) / SAMPLE_RATE);
    }
    if (envelope > 0) {
        phase += phase_step;
        const int v = sine[phase >> 24] * ramp[envelope] / 255;
        out = (int8_t)(v * cfg.volume / proto::VOLUME_MAX);
    } else {
        phase = 0;
    }
    sigmadelta_ll_set_duty(&SIGMADELTA, (sigmadelta_channel_t)SD_CHANNEL, out);
}

// --- loop(): USB and settings ---------------------------------------------

Preferences prefs;
uint32_t last_heartbeat_ms = 0;

void send_frame(uint8_t type, const uint8_t *payload, uint8_t len) {
    uint8_t buf[proto::MAX_PAYLOAD + 4];
    buf[0] = proto::SOF;
    buf[1] = type;
    buf[2] = len;
    memcpy(buf + 3, payload, len);
    buf[3 + len] = proto::crc8(buf + 1, len + 2);
    Serial.write(buf, len + 4);
}

void put_u16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }
void put_u32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = v >> (8 * i); }

void encode_config(const KeyerConfig &c, uint8_t *p) {
    p[0] = c.mode;
    p[1] = c.wpm;
    p[2] = c.weight;
    p[3] = c.flags;
    put_u16(p + 4, c.tone_hz);
    p[6] = c.volume;
    p[7] = 0;
}

KeyerConfig decode_config(const uint8_t *p) {
    KeyerConfig c;
    c.mode = p[0];
    c.wpm = p[1];
    c.weight = p[2];
    c.flags = p[3];
    c.tone_hz = p[4] | (p[5] << 8);
    c.volume = p[6];
    c.clamp();
    return c;
}

void send_hello() {
    const uint8_t p[3] = {proto::VERSION, FW_MAJOR, FW_MINOR};
    send_frame(proto::MSG_HELLO, p, sizeof p);
}

void send_config() {
    uint8_t p[proto::CONFIG_SIZE];
    encode_config(configs[active_config], p);
    send_frame(proto::MSG_CONFIG, p, sizeof p);
}

void apply_config(const KeyerConfig &c) {
    // The interrupt reads only configs[active_config]; the other half is
    // written, then switched over - a single byte.
    const uint8_t spare = active_config ^ 1;
    configs[spare] = c;
    active_config = spare;
}

void store_config(const KeyerConfig &c) {
    uint8_t p[proto::CONFIG_SIZE];
    encode_config(c, p);
    prefs.putBytes("cfg", p, sizeof p);
}

void handle_frame(uint8_t type, const uint8_t *payload, uint8_t len) {
    if (type == proto::MSG_QUERY) {
        send_hello();
        send_config();
    } else if (type == proto::MSG_SET_CONFIG && len == proto::CONFIG_SIZE) {
        const KeyerConfig c = decode_config(payload);
        apply_config(c);
        store_config(c);
        send_config();
    }
}

// Receive: one byte at a time, restart at the next SOF.
struct Receiver {
    uint8_t buf[proto::MAX_PAYLOAD + 3];
    uint8_t pos = 0;

    void feed(uint8_t b) {
        if (pos == 0) {
            if (b == proto::SOF) buf[pos++] = b;
            return;
        }
        buf[pos++] = b;
        if (pos == 3 && buf[2] > proto::MAX_PAYLOAD) {
            pos = 0;
            return;
        }
        if (pos >= 3 && pos == buf[2] + 4) {
            const uint8_t len = buf[2];
            if (proto::crc8(buf + 1, len + 2) == buf[3 + len])
                handle_frame(buf[1], buf + 3, len);
            pos = 0;
        }
    }
} receiver;

void drain_edges() {
    while (ring_tail != ring_head) {
        const Edge e = ring[ring_tail];
        ring_tail = (ring_tail + 1) & (RING_SIZE - 1);
        uint8_t p[proto::KEY_PAYLOAD];
        put_u16(p, e.seq);
        p[2] = e.state;
        put_u32(p + 3, e.t_us);
        send_frame(proto::MSG_KEY, p, sizeof p);
    }
}

void send_heartbeat() {
    uint8_t p[proto::KEY_PAYLOAD];
    put_u16(p, (uint16_t)(edge_seq - 1));
    p[2] = key_state;
    put_u32(p + 3, (uint32_t)esp_timer_get_time());
    send_frame(proto::MSG_HEARTBEAT, p, sizeof p);
}

}  // namespace

void setup() {
    Serial.setTxTimeoutMs(0);  // never block without a PC
    Serial.begin(115200);

    pinMode(PIN_DIT, INPUT_PULLUP);
    pinMode(PIN_DAH, INPUT_PULLUP);
    pinMode(PIN_KEY_OUT, OUTPUT);
    digitalWrite(PIN_KEY_OUT, LOW);

    for (int i = 0; i < 256; i++) sine[i] = (int8_t)lroundf(127.0f * sinf(i * 2.0f * (float)M_PI / 256.0f));
    for (int i = 0; i <= RAMP_SAMPLES; i++) {
        const float s = sinf((float)M_PI / 2.0f * i / RAMP_SAMPLES);
        ramp[i] = (uint8_t)lroundf(255.0f * s * s);
    }

    prefs.begin("cwkeyer", false);
    KeyerConfig c;
    uint8_t p[proto::CONFIG_SIZE];
    if (prefs.getBytes("cfg", p, sizeof p) == sizeof p) c = decode_config(p);
    configs[0] = configs[1] = c;

    sigmaDeltaSetup(PIN_TONE, SD_CHANNEL, 312500);
    sigmaDeltaWrite(SD_CHANNEL, 128);

    hw_timer_t *timer = timerBegin(0, 80, true);  // 1 MHz
    timerAttachInterrupt(timer, on_tick, true);
    timerAlarmWrite(timer, TICK_US, true);
    timerAlarmEnable(timer);
}

void loop() {
    while (Serial.available() > 0) receiver.feed((uint8_t)Serial.read());
    drain_edges();
    const uint32_t ms = millis();
    if (ms - last_heartbeat_ms >= proto::HEARTBEAT_MS) {
        last_heartbeat_ms = ms;
        send_heartbeat();
    }
    delay(1);
}
