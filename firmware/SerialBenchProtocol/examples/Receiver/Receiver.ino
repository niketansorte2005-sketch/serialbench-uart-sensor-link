#include <SerialBench.h>
using namespace serialbench;
Decoder decoder;
Monitor monitor;
uint32_t lastReport = 0;
void setup() {
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, 16, 17);
    Serial.println("SerialBench receiver");
}
void loop() {
    Sample sample;
    // Bounded work keeps status reporting responsive even during noisy input.
    for (int i = 0; i < 128 && Serial2.available(); ++i) {
        Parse result = decoder.feed(uint8_t(Serial2.read()), sample);
        if (result == Parse::BadFrame) Serial.println(name(monitor.bad_frame()));
        if (result == Parse::SampleReady) {
            Event event = monitor.accept(sample, millis());
            Serial.printf("%s boot=%u seq=%u adc=%u\n", name(event),
                unsigned(sample.boot), unsigned(sample.seq), unsigned(sample.adc));
        }
    }
    uint32_t now = millis();
    if (now - lastReport >= 1000) {
        lastReport = now;
        const auto& c = monitor.counts();
        Serial.printf("%s accepted=%lu missed=%lu bad=%lu duplicate=%lu stale=%lu resets=%lu\n",
            name(monitor.status(now)), (unsigned long)c.accepted, (unsigned long)c.missing,
            (unsigned long)c.invalid, (unsigned long)c.duplicates, (unsigned long)c.stale,
            (unsigned long)c.resets);
    }
}
