## V0.3.1 — experimental TX

GPIO12 (D6) drives the external active-high high-side transistor stage; LOW releases the bus. GPIO14 (D5) remains RX through the divider. Never connect GPIO directly to ESI. Test with a 10 kΩ dummy load and scope before connecting the Philips equipment. Since v0.3.1, each Send click transmits one frame immediately without arming. Bus-idle and timing checks remain. Raw replay uses 442 µs half bits, not exact measured edge timings. RX stays enabled; self-transmissions may appear in capture. Bus-idle and low-slot checks are best effort, not guaranteed collision protection. WiFi interrupt jitter may abort a frame. No automatic repeat or toggle tracking. Source notifications are experimental, not verified input selection commands. Build and hardware testing pending.

# Receive-only interface

ESI RCA center -> 10 kΩ -> GPIO14 (D5); GPIO14 -> 15 kΩ -> GND. RCA shield -> GND. Power development board via USB. Verify common ground is safe and bus loading is acceptable. Never connect 5 V directly to GPIO. Divider is provisional; add suitable protection for permanent installation. No TX circuit yet.
