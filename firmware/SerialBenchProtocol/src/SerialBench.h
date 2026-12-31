#pragma once
#include <stdint.h>
#include <stddef.h>

namespace serialbench {
constexpr size_t raw_size = 14, encoded_size = 15, frame_size = 16;
struct Sample {
    uint16_t boot, seq;
    uint32_t uptime_ms;
    uint16_t adc;
};
uint16_t crc16(const uint8_t* bytes, size_t n);
// Returns 0 for an invalid sample; output includes the zero delimiter.
size_t encode(const Sample& sample, uint8_t (&out)[frame_size]);

enum class Parse { None, SampleReady, BadFrame };
class Decoder {
    uint8_t buffer_[encoded_size] = {};
    size_t used_ = 0;
    bool dropping_ = false;
public:
    Parse feed(uint8_t byte, Sample& result);
};

enum class Status { Waiting, Healthy, Degraded, Offline };
enum class Event { Accepted, Gap, NewBoot, Duplicate, Stale, BadFrame };
struct Counters {
    uint32_t accepted = 0, missing = 0, duplicates = 0, stale = 0, invalid = 0, resets = 0;
};
class Monitor {
    bool seen_ = false;
    uint8_t streak_ = 0;
    uint32_t last_ms_ = 0;
    Sample latest_ = {};
    Counters counts_ = {};
public:
    Event accept(const Sample& sample, uint32_t now);
    Event bad_frame();
    Status status(uint32_t now) const;
    const Counters& counts() const { return counts_; }
    const Sample& latest() const { return latest_; }
    bool has_sample() const { return seen_; }
};
const char* name(Status status);
const char* name(Event event);
}
