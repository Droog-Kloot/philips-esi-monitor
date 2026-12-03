# Philips ESI Monitor

Independent, AI-assisted reverse-engineering project for Philips 900 Series ESI. Not affiliated with Philips.

## v0.2.1 (experimental)
ESP8266 receive-only monitor with 64-frame rolling RAM buffer, measurement labels, automatic Manchester alignment, waveform display, adjustable half-bit timing and streamed JSON export. Older frames are overwritten; export frequently. Wi-Fi activity may cause capture loss; check the lost-edge counter. Not yet compiled or hardware-tested.

## Installation
Install ESP8266 Arduino core, select NodeMCU 1.0 (ESP-12E Module) if applicable, and upload `firmware/esi_monitor/esi_monitor.ino`. Connect to Philips-ESI (password philips900), then open http://192.168.4.1. Set a label before each action, export JSON after each test series. Pause stops browser polling only.

See [hardware](hardware/README.md) and [protocol](protocol/README.md). No transmission is implemented.
