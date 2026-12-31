#include "SerialBench.h"

namespace serialbench {
namespace {
void put16(uint8_t* p, uint16_t x) { p[0] = uint8_t(x); p[1] = uint8_t(x >> 8); }
uint16_t get16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
void put32(uint8_t* p, uint32_t x) { for (int i = 0; i < 4; ++i) p[i] = uint8_t(x >> (8*i)); }
uint32_t get32(const uint8_t* p) {
    uint32_t r = 0; for (int i = 0; i < 4; ++i) r |= uint32_t(p[i]) << (8*i);
    return r;
}
bool newer(uint16_t a, uint16_t b) {
    const uint16_t delta = uint16_t(a - b);
    return delta != 0 && delta < 0x8000;
}
void bump(uint32_t& count, uint32_t add = 1) {
    count = add > UINT32_MAX - count ? UINT32_MAX : count + add;
}
bool unpack(const uint8_t* in, size_t len, Sample& out) {
    uint8_t raw[raw_size];
    size_t read = 0, write = 0;
    while (read < len) {
        uint8_t code = in[read++];
        if (code == 0 || size_t(code - 1) > len - read) return false;
        for (uint8_t i = 1; i < code; ++i) {
            if (write == raw_size || in[read] == 0) return false;
            raw[write++] = in[read++];
        }
        if (code != 255 && read < len) {
            if (write == raw_size) return false;
            raw[write++] = 0;
        }
    }
    if (write != raw_size || raw[0] != 1 || raw[1] != 1) return false;
    if (crc16(raw, raw_size - 2) != get16(raw + raw_size - 2)) return false;
    const uint16_t adc = get16(raw + 10);
    if (adc > 4095) return false;
    out = Sample{get16(raw+2), get16(raw+4), get32(raw+6), adc};
    return true;
}
}

uint16_t crc16(const uint8_t* bytes, size_t n) {
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < n; ++i) {
        crc ^= uint16_t(bytes[i]) << 8;
        for (int bit = 0; bit < 8; ++bit)
            crc = uint16_t((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    return crc;
}

size_t encode(const Sample& sample, uint8_t (&out)[frame_size]) {
    if (sample.adc > 4095) return 0;
    uint8_t raw[raw_size] = {1, 1};
    put16(raw+2, sample.boot); put16(raw+4, sample.seq);
    put32(raw+6, sample.uptime_ms); put16(raw+10, sample.adc);
    put16(raw+12, crc16(raw, 12));
    size_t head = 0, write = 1;
    uint8_t code = 1;
    for (uint8_t byte : raw) {
        if (byte == 0) { out[head] = code; head = write++; code = 1; }
        else { out[write++] = byte; ++code; }
    }
    out[head] = code; out[write++] = 0;
    return write;
}

Parse Decoder::feed(uint8_t byte, Sample& result) {
    if (byte == 0) {
        if (dropping_) { dropping_ = false; used_ = 0; return Parse::BadFrame; }
        if (used_ == 0) return Parse::None;
        bool ok = unpack(buffer_, used_, result);
        used_ = 0;
        return ok ? Parse::SampleReady : Parse::BadFrame;
    }
    if (!dropping_) {
        if (used_ == encoded_size) { dropping_ = true; used_ = 0; }
        else buffer_[used_++] = byte;
    }
    return Parse::None;
}

Event Monitor::bad_frame() {
    bump(counts_.invalid); streak_ = 0; return Event::BadFrame;
}
Event Monitor::accept(const Sample& sample, uint32_t now) {
    if (sample.adc > 4095) return bad_frame();
    Event event = Event::Accepted;
    bool contiguous = seen_ && status(now) != Status::Offline;
    if (seen_ && sample.boot != latest_.boot) {
        if (!newer(sample.boot, latest_.boot)) { bump(counts_.stale); return Event::Stale; }
        bump(counts_.resets); event = Event::NewBoot; contiguous = false;
    } else if (seen_) {
        const uint16_t delta = uint16_t(sample.seq - latest_.seq);
        if (delta == 0) { bump(counts_.duplicates); return Event::Duplicate; }
        if (!newer(sample.seq, latest_.seq)) { bump(counts_.stale); return Event::Stale; }
        if (delta > 1) { bump(counts_.missing, delta-1); event = Event::Gap; contiguous = false; }
    }
    if (!contiguous) streak_ = 1;
    else if (streak_ < 2) ++streak_;
    seen_ = true; latest_ = sample; last_ms_ = now; bump(counts_.accepted);
    return event;
}
Status Monitor::status(uint32_t now) const {
    if (!seen_) return Status::Waiting;
    const uint32_t age = now - last_ms_;
    if (age >= 3000) return Status::Offline;
    if (age >= 1500 || streak_ < 2) return Status::Degraded;
    return Status::Healthy;
}
const char* name(Status s) {
    switch(s) {
        case Status::Waiting: return "waiting"; case Status::Healthy: return "healthy";
        case Status::Degraded: return "degraded"; case Status::Offline: return "offline";
    }
    return "unknown";
}
const char* name(Event e) {
    switch(e) {
        case Event::Accepted: return "accepted"; case Event::Gap: return "gap";
        case Event::NewBoot: return "new_boot"; case Event::Duplicate: return "duplicate";
        case Event::Stale: return "stale"; case Event::BadFrame: return "bad_frame";
    }
    return "unknown";
}
}
