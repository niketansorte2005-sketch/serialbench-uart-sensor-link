# Wire format and receiver policy

## Connection and frame

UART 115200 baud, 8N1, unidirectional sensor-to-monitor. The payload has a fixed versioned layout. All multi-byte integer fields are little endian.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 1 | Version = 1 |
| 1 | 1 | Message type = 1 (sample) |
| 2 | 2 | Persisted sender boot ID |
| 4 | 2 | Sample sequence |
| 6 | 4 | Sender uptime in milliseconds |
| 10 | 2 | Raw ADC counts (0–4095) |
| 12 | 2 | CRC of bytes 0–11 |

The CRC uses polynomial 0x1021, initial value 0xFFFF, no reflection or final XOR. Reference check: ASCII 123456789 produces 0x29B1. The 14 raw bytes are encoded with Consistent Overhead Byte Stuffing (COBS), resulting in 15 nonzero bytes for this payload. One zero byte terminates each frame. Total wire size: 16 bytes, or 160 serial bits at 8N1 (about 1.39 ms at 115200 baud, a theoretical calculation, not a measured result).

The decoder accumulates nonzero bytes until a delimiter, rejects bad length, malformed COBS, unsupported header, invalid ADC or CRC mismatch, and then returns to a clean frame boundary. More than 15 pending bytes cause discard-until-delimiter. Empty delimiters are ignored.

## Sequence and boot IDs

For unsigned 16-bit sequence IDs, delta = (new - last) mod 65536. Delta 0 is duplicate, 1 is consecutive, 2–32767 means a gap, and 32768–65535 means stale or ambiguous. A gap adds delta minus one to the missing counter; duplicates and stale frames never replace last accepted data. A newer boot ID uses the same half-range comparison and clears the consecutive-sample streak, but does not erase diagnostic totals. A previous boot is stale. The first received valid sample establishes the baseline.

The sender stores one boot-counter increment per restart in ESP32 NVS; it will stop sending if persisting fails. Erased NVS or replacement sender requires receiver restart/re-pairing. Over half a sequence or boot-ID range is ambiguous by design. There is no cryptographic authentication; CRC protects against accidental bit errors, not deliberate tampering. Out-of-range data is rejected.

## Health state

- Waiting: no valid sample accepted yet.
- Healthy: at least two accepted consecutive samples, fresh last sample.
- Degraded: first sample, gap, restart, invalid frame, or last sample age at least 1500 ms.
- Offline: last accepted sample age at least 3000 ms, regardless of counter state.
- A duplicate or stale frame is counted but does not refresh the timer. Following offline, two valid consecutive samples are required to restore healthy.

Timeout comparison uses unsigned 32-bit subtraction, tested across one millisecond timer rollover. Extremely long periods with no accepted data of a full counter period (~49.7 days) need a higher-level persistent watchdog or wider timebase; no uptime guarantee is made. Sender uptime is metadata only. Receiver keeps last accepted ADC even while offline, so downstream applications must consult the health state before using the value.
