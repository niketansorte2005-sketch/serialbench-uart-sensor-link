# Low-voltage bench setup

## Bill of materials

| Qty | Part | Purpose |
|---:|---|---|
| 2 | ESP32-WROOM-32 development boards | Sensor transmitter and receiver |
| 2 | USB data cables | Board power, upload and logging |
| 2 | Jumper wires | Common ground and one UART signal |
| 1 optional | 10 kΩ potentiometer | Adjustable raw ADC input |
| 3 optional | Jumper wires | Potentiometer wiring |

This pinout targets classic ESP32-WROOM-32 boards with exposed GPIO16/17/34. Boards with PSRAM or other ESP32 variants may reserve or remap pins; consult your board pinout first.

## Wiring

```text
  ESP32 sender                        ESP32 receiver
  [USB to PC]                         [USB to PC]
      GPIO17 TX2 ----------------------> GPIO16 RX2
      GND ------------------------------ GND

  Optional potentiometer on sender:
      3V3 ---- outer terminal
      GND ---- other outer terminal
      GPIO34 - wiper
```

Disconnect USB power while wiring. Both boards are 3.3 V logic; never connect a 5 V TTL, conventional RS-232 interface or mains-powered circuit directly to these pins. Do not tie the two boards' power rails together when powered separately. Use a short bench jumper. The optional potentiometer is raw ADC only, not a calibrated light or voltage measurement; keep input within the board's safe range.

## Planned physical checks (not executed)

1. Install Arduino IDE and the ESP32 board package. Copy the protocol library into the sketchbook libraries folder. Open the supplied Sender and Receiver examples and compile for your specific board.
2. Upload sender and receiver separately, then wire as above. Open the receiver serial monitor at 115200 baud.
3. With synthetic mode active, verify incrementing sequence numbers and the 1200–2080 count repeating pattern. Allow two samples for healthy state.
4. Remove the TX-to-RX jumper (leave ground). Check degraded after roughly 1.5 seconds and offline after 3 seconds from last accepted sample.
5. Reconnect; check inferred sequence gap and recovery after consecutive samples. Reset sender; verify a new boot ID and recovery.
6. If using a compatible 3.3 V logic analyzer, measure bit timing and decode 115200 8N1. Compare actual frame bytes against the protocol specification.
7. If using a potentiometer, change usePotentiometer to true, upload, and sweep the wiper safely. Compare receiver ADC values with sender measurements; do not infer calibrated voltage.

The host lab verifies framing and state logic without hardware. These steps are a test plan, not evidence of a completed physical build.
