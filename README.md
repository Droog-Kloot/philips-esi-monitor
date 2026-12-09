# V0.6.0 — Home Assistant GUI integration

Update ESP firmware to 0.6.0 first. In HACS add https://github.com/Droog-Kloot/philips-esi-monitor as a custom repository, category Integration. Download the default branch if offered (no release tag yet). Alternatively copy custom_components/philips_esi into /config/custom_components/philips_esi. Remove the old platform: philips_esi YAML block before restarting HA. Settings > Devices & services > Add integration > Philips ESI. Enter ESP IPv4 address or hostname, name and connected decks. mDNS discovery is also implemented. No MQTT required for the new integration. Existing MQTT discovery remains enabled if configured.

Native media player supports source, volume steps and source-dependent transport. Mute and standby are separate buttons; state is unknown. Source feedback is optimistic after transmission and updated by observed frames. Idle is a placeholder, not actual playback state. FR931 commands not validated. Existing optional MQTT hold-volume card still requires manual resource registration and MQTT; native press-and-hold is not implemented. HTTP API is unauthenticated; trusted isolated LAN only. Firmware and HA integration not compiled or runtime tested. HACS installation not verified and repository not in default catalog.


## V0.5.0 — network integration

Install Arduino library **PubSubClient** by Nick O'Leary. LittleFS and ArduinoOTA are included with the ESP8266 Arduino core. Select a flash layout with a filesystem and OTA space (e.g. 4 MB with 1 MB FS on a 4 MB module). First upload via USB.

Connect to Philips-ESI-<chipid> (password philips900), browse http://192.168.4.1, open Settings and enter WiFi SSID/password, MQTT host/port/user/password and optional OTA password. Save restarts. AP remains available. Settings are stored in LittleFS in plaintext; blank password fields preserve existing values. Trusted isolated LAN only: HTTP and MQTT are not encrypted or authenticated by the ESP web server. Do not expose to internet. OTA is disabled until a password is configured.

MQTT prefix philips_esi/esi-<chipid>. Home Assistant discovery publishes buttons, source select and last observed play-event sensors. Source state inferred from observed ESI source messages (including own TX); not independently confirmed. Playback event is not a continuous playback state. No absolute volume or mute state yet. FR931 selection changes discovery device name only; commands and source list still require FR931 validation. MQTT command messages must not be retained. Network operations may delay capture. Build and hardware validation pending.

## V0.4.0

Remote, Monitor and Command Builder tabs. Existing amplifier source and volume/mute presets retained. Transport encoder uses 28-bit `01 01 A CC` (A is a single address nibble), Manchester 01=1 / 10=0, leading high half-bit and trailing idle low omitted, 442 us half-bit. Addresses FC930=2, CD940=4, DCC951=7. Bit 7 defaults on for transport; bit 6 and 7 selectable in builder. FC930 next/previous silence search confirmed by user. CD/DCC digits and transport controls included; not every combination independently tested. Volume hold sends alternating existing A/B presets at a bounded browser-controlled rate, stops on release/blur/error. Monitor retains 64 frames and JSON export. Encoder reference algorithm checked against three known working raw strings (FC930 play/stop and DCC next without bit 7). Firmware compilation and hardware validation pending. Existing bus checks are best effort. No wiring changes.

## V0.3.1 — experimental TX

GPIO12 (D6) drives the external active-high high-side transistor stage; LOW releases the bus. GPIO14 (D5) remains RX through the divider. Never connect GPIO directly to ESI. Test with a 10 kΩ dummy load and scope before connecting the Philips equipment. Since v0.3.1, each Send click transmits one frame immediately without arming. Bus-idle and timing checks remain. Raw replay uses 442 µs half bits, not exact measured edge timings. RX stays enabled; self-transmissions may appear in capture. Bus-idle and low-slot checks are best effort, not guaranteed collision protection. WiFi interrupt jitter may abort a frame. No automatic repeat or toggle tracking. Source notifications are experimental, not verified input selection commands. Build and hardware testing pending.

# Philips ESI Monitor

Independent, AI-assisted reverse-engineering project for Philips 900 Series ESI. Not affiliated with Philips.

## v0.2.1 (experimental)
ESP8266 receive-only monitor with 64-frame rolling RAM buffer, measurement labels, automatic Manchester alignment, waveform display, adjustable half-bit timing and streamed JSON export. Older frames are overwritten; export frequently. Wi-Fi activity may cause capture loss; check the lost-edge counter. Not yet compiled or hardware-tested.

## Installation
Install ESP8266 Arduino core, select NodeMCU 1.0 (ESP-12E Module) if applicable, and upload `firmware/esi_monitor/esi_monitor.ino`. Connect to Philips-ESI (password philips900), then open http://192.168.4.1. Set a label before each action, export JSON after each test series. Pause stops browser polling only.

See [hardware](hardware/README.md) and [protocol](protocol/README.md). No transmission is implemented.
