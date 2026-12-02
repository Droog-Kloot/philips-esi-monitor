# Observations

FA930, CD940, DCC951 and FC930 tested. FR931 not yet tested. Idle 0 V, high approximately 5 V. Typical short high/low pulses 449/435 us; long high/low 890/876 us. Manchester offset 1 worked on recorded complete frames. Frame boundaries and final idle half-bit remain unresolved. Hex is MSB-first grouping of complete decoded octets, not proven protocol fields. Candidate signatures are correlations, not verified transmit commands. Groups use a heuristic 500 ms inter-frame gap.

Local PLAY observations (prefixes): CD940 21 04 01 41 followed by 21 50; DCC951 21 04 01 71 followed by 21 40; FC930 21 04 01 21 followed by 21 70. All followed by 41 00 31 and 41 00 81 prefixes. Sender identities and semantics are unverified.
