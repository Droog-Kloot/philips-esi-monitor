## 0.3.1
- Remove manual TX arming; retain one frame per request and bus/timing checks.
- Build validation pending.

## V0.3.1 — experimental TX

GPIO12 (D6) drives the external active-high high-side transistor stage; LOW releases the bus. GPIO14 (D5) remains RX through the divider. Never connect GPIO directly to ESI. Test with a 10 kΩ dummy load and scope before connecting the Philips equipment. Since v0.3.1, each Send click transmits one frame immediately without arming. Bus-idle and timing checks remain. Raw replay uses 442 µs half bits, not exact measured edge timings. RX stays enabled; self-transmissions may appear in capture. Bus-idle and low-slot checks are best effort, not guaranteed collision protection. WiFi interrupt jitter may abort a frame. No automatic repeat or toggle tracking. Source notifications are experimental, not verified input selection commands. Build and hardware testing pending.

# Changelog

## 0.2.1
- Reduce frame capacity to 64 and interrupt queue to 512 to address ESP8266 linker DRAM overflow.
- Compilation and hardware validation pending.

## 0.2
- Compact 200-frame rolling capture buffer and streamed JSON.
- Labels, waveform rendering, automatic alignment, timing control and candidate signatures.
- Receive only; compilation and hardware validation pending.
