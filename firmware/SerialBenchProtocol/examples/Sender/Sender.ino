#include <SerialBench.h>
#include <Preferences.h>
using namespace serialbench;

// Generic ESP32-WROOM-32 dev board; UART2 is separate from USB logging.
const bool usePotentiometer = false;
uint16_t bootId, sequenceNumber = 0;
uint32_t lastSend;
void setup() {
    Serial.begin(115200);
    Serial2.begin(115200, SERIAL_8N1, 16, 17);
    analogReadResolution(12);
    Preferences prefs;
    if (!prefs.begin("serialbench", false)) {
        Serial.println("NVS unavailable; telemetry disabled");
        while (true) delay(1000);
    }
    bootId = uint16_t(prefs.getUShort("boot", 0) + 1);
    if (prefs.putUShort("boot", bootId) != sizeof(uint16_t)) {
        Serial.println("Could not persist boot ID; telemetry disabled");
        while (true) delay(1000);
    }
    prefs.end();
    lastSend = millis() - 1000;
}
void loop() {
    uint32_t now = millis();
    if (now - lastSend < 1000) return;
    lastSend = now;
    uint16_t adc = usePotentiometer ? uint16_t(analogRead(34))
        : uint16_t(1200 + (sequenceNumber % 12) * 80);
    Sample sample{bootId, sequenceNumber++, now, adc};
    uint8_t bytes[frame_size];
    size_t size = encode(sample, bytes);
    if (size) Serial2.write(bytes, size);
}
