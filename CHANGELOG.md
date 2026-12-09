## V0.4.0

Remote, Monitor and Command Builder tabs. Existing amplifier source and volume/mute presets retained. Transport encoder uses 28-bit `01 01 A CC` (A is a single address nibble), Manchester 01=1 / 10=0, leading high half-bit and trailing idle low omitted, 442 us half-bit. Addresses FC930=2, CD940=4, DCC951=7. Bit 7 defaults on for transport; bit 6 and 7 selectable in builder. FC930 next/previous silence search confirmed by user. CD/DCC digits and transport controls included; not every combination independently tested. Volume hold sends alternating existing A/B presets at a bounded browser-controlled rate, stops on release/blur/error. Monitor retains 64 frames and JSON export. Encoder reference algorithm checked against three known working raw strings (FC930 play/stop and DCC next without bit 7). Firmware compilation and hardware validation pending. Existing bus checks are best effort. No wiring changes.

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
