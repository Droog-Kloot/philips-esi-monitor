## V0.3.1 — experimental TX

GPIO12 (D6) drives the external active-high high-side transistor stage; LOW releases the bus. GPIO14 (D5) remains RX through the divider. Never connect GPIO directly to ESI. Test with a 10 kΩ dummy load and scope before connecting the Philips equipment. Since v0.3.1, each Send click transmits one frame immediately without arming. Bus-idle and timing checks remain. Raw replay uses 442 µs half bits, not exact measured edge timings. RX stays enabled; self-transmissions may appear in capture. Bus-idle and low-slot checks are best effort, not guaranteed collision protection. WiFi interrupt jitter may abort a frame. No automatic repeat or toggle tracking. Source notifications are experimental, not verified input selection commands. Build and hardware testing pending.

# Philips ESI Monitor

Independent, AI-assisted reverse-engineering project for Philips 900 Series ESI. Not affiliated with Philips.

## v0.2.1 (experimental)
ESP8266 receive-only monitor with 64-frame rolling RAM buffer, measurement labels, automatic Manchester alignment, waveform display, adjustable half-bit timing and streamed JSON export. Older frames are overwritten; export frequently. Wi-Fi activity may cause capture loss; check the lost-edge counter. Not yet compiled or hardware-tested.

## Installation
Install ESP8266 Arduino core, select NodeMCU 1.0 (ESP-12E Module) if applicable, and upload `firmware/esi_monitor/esi_monitor.ino`. Connect to Philips-ESI (password philips900), then open http://192.168.4.1. Set a label before each action, export JSON after each test series. Pause stops browser polling only.

See [hardware](hardware/README.md) and [protocol](protocol/README.md). No transmission is implemented.
