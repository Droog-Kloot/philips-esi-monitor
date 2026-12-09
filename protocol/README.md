## V0.4.0

Remote, Monitor and Command Builder tabs. Existing amplifier source and volume/mute presets retained. Transport encoder uses 28-bit `01 01 A CC` (A is a single address nibble), Manchester 01=1 / 10=0, leading high half-bit and trailing idle low omitted, 442 us half-bit. Addresses FC930=2, CD940=4, DCC951=7. Bit 7 defaults on for transport; bit 6 and 7 selectable in builder. FC930 next/previous silence search confirmed by user. CD/DCC digits and transport controls included; not every combination independently tested. Volume hold sends alternating existing A/B presets at a bounded browser-controlled rate, stops on release/blur/error. Monitor retains 64 frames and JSON export. Encoder reference algorithm checked against three known working raw strings (FC930 play/stop and DCC next without bit 7). Firmware compilation and hardware validation pending. Existing bus checks are best effort. No wiring changes.

# Observations

FA930, CD940, DCC951 and FC930 tested. FR931 not yet tested. Idle 0 V, high approximately 5 V. Typical short high/low pulses 449/435 us; long high/low 890/876 us. Manchester offset 1 worked on recorded complete frames. Frame boundaries and final idle half-bit remain unresolved. Hex is MSB-first grouping of complete decoded octets, not proven protocol fields. Candidate signatures are correlations, not verified transmit commands. Groups use a heuristic 500 ms inter-frame gap.

Local PLAY observations (prefixes): CD940 21 04 01 41 followed by 21 50; DCC951 21 04 01 71 followed by 21 40; FC930 21 04 01 21 followed by 21 70. All followed by 41 00 31 and 41 00 81 prefixes. Sender identities and semantics are unverified.
