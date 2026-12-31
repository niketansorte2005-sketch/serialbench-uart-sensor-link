# SerialBench: UART Sensor Link Lab

[![Tests](https://github.com/niketansorte2005-sketch/serialbench-uart-sensor-link/actions/workflows/ci.yml/badge.svg)](https://github.com/niketansorte2005-sketch/serialbench-uart-sensor-link/actions/workflows/ci.yml)

A small embedded communication system for a common instrumentation problem: a sensor node keeps transmitting readings, but the receiver must not mistake corrupted, duplicated or old data for current measurements. SerialBench provides the sender and receiver firmware, a portable C++ protocol library and a host-side fault-injection lab.

![State trace from the reproducible synthetic fault-injection demo](docs/demo/timeline.svg)

The chart shows 17 logged observations from a deliberately interrupted 14-second simulated link. A delayed reading turns the receiver amber, a silent link turns it red, and valid readings restore green. Corrupted and duplicate packets do not overwrite the last accepted sensor value. [CSV trace](docs/demo/trace.csv) · [HTML report source](docs/demo/report.html) · [Passed host CI run](https://github.com/niketansorte2005-sketch/serialbench-uart-sensor-link/actions/runs/52887413283).

## System architecture

```text
Sender (ESP32)                         Receiver (ESP32)
  12-bit ADC / synthetic value            UART byte stream
           |                                      |
  boot ID + sequence + uptime             bounded COBS decoder
           |                                      |
  CRC-16 + COBS frame  -- 3.3 V UART -->  CRC / version validation
                                                   |
                                          sequence-aware monitor
                                                   |
                                          USB serial status display

Host lab uses the same C++ codec and monitor, injects link faults,
and exports a CSV trace to an offline Python HTML/SVG report.
```

### Important design decisions

- Zero-delimited COBS frames let the decoder recover after a corrupt or oversized packet.
- CRC-16/CCITT-FALSE catches accidental corruption; sequence numbers identify missing, duplicate and late packets.
- A persisted 16-bit sender boot counter distinguishes an ordinary sender restart from an old frame.
- Timeout uses the receiver's local millisecond clock, not the sender's timestamp.
- The decoder uses a 15-byte buffer and discards excess input until the next delimiter. No heap allocation is required in the embedded protocol library.
- Health states are **waiting**, **healthy**, **degraded**, and **offline**. Rejected frames do not refresh the last valid sample time.

## Run the lab without hardware

Requirements: GNU Make, a C++11-compatible compiler (g++ or clang++), Python 3.9+. No third-party Python packages. On Windows use WSL or a compatible GNU toolchain.

```sh
make clean test demo
```

Open `build/demo/report.html` in a browser. The matching SVG and JSON summary are also in that directory. To run just the simulator and report:

```sh
make all
mkdir -p build/demo
./build/link_lab build/demo/trace.csv
python3 tools/report.py build/demo/trace.csv build/demo
```

## Observed host demonstration

| Metric | Actual result |
|---|---:|
| Logged observations | 17 |
| Accepted samples | 8 |
| Inferred missing samples | 3 |
| Duplicate samples ignored | 1 |
| Stale samples ignored | 2 |
| Invalid frames rejected | 2 |
| Sender boot changes detected | 1 |

The final state is offline because the scenario ends with the cable disconnected. Inspect the trace for transitions and last accepted values; the diagram gives equally spaced observations, not measured time spent in each state.

## Hardware setup

Use two generic classic ESP32-WROOM-32 development boards with 3.3 V UART logic. Power the boards through USB, share ground and connect **sender GPIO17 (TX2) to receiver GPIO16 (RX2)**. Leave both other UART pins unconnected. The sender produces a synthetic 12-bit ADC sequence by default. Optional: connect a 10 kΩ potentiometer between 3V3 and GND with its wiper on sender GPIO34; substitute real ADC readings by changing `usePotentiometer` to `true`.

Install the Arduino ESP32 board package, copy `firmware/SerialBenchProtocol` to the Arduino sketchbook libraries folder, restart the IDE, and open the Sender and Receiver examples. Upload to the corresponding boards and open the receiver USB serial monitor at 115200 baud. See [the bench procedure](docs/hardware.md) for wiring, materials and checks. Do not connect 5 V logic, RS-232 voltages or supply rails between two USB-powered boards.

## Tests

Local host execution: **10 C++ test groups** (including 4,096 codec round trips) and **8 Python integration/report tests** passed. Cases cover the CRC reference vector, malformed input, buffer overflow, missing delimiters, sequence/clock wrap, duplicate/stale rejection, reboot recovery, timeout, trace validation and report output. See [validation details](docs/validation.md).

The firmware examples are supplied for a hardware follow-up. No ESP32 compiler, oscilloscope, physical UART timing or board test was available for this release. Host results do not prove electrical reliability or real-time behavior.

## Repository layout

- `firmware/SerialBenchProtocol/` — reusable protocol and monitor, Arduino examples
- `host/link_lab.cpp` — deterministic fault-injection scenario
- `tools/report.py` — validates trace and renders HTML/SVG/JSON output
- `tests/` — C++ and Python automated tests
- `docs/` — packet specification, wiring, validation and demo evidence

## Practical applications and next steps

Remote temperature or light monitoring, equipment diagnostics and lab serial communication exercises are good fits. This is a one-way demonstration, not a guaranteed-delivery protocol: there is no acknowledgment, retransmission or encryption. Future work could add a physical logic-analyzer capture, receiver-configurable sample interval, acknowledgment policy and authenticated telemetry.

Original AI-assisted portfolio implementation; hardware testing and personal authorship are not claimed. Released under the [MIT License](LICENSE).
