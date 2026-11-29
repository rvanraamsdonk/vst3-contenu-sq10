# Quality: what is exact, what is estimated, what is open

Version 0.3.1. Checked in the cloud (GCC, headless): 407 core checks, 373 plugin checks, CPU 0.24% of one
core at 48 kHz. Not yet opened in a host by us; `build.sh` ran on the Mac for 626dc23 (tests and auval pass); `build.cmd` has not run yet.

| # | Finding | State |
|---|---|---|
| 1 | Counter, decoders, row flip-flop, stop logic and standby reset follow the gates of the diagram; function tests 3 to 39 pass as tests. | exact (from the diagram) |
| 2 | RESET IN sets the first flip-flop (step 1) and clears the others: the junction dot is not printed. Inferred from the owner's manual p. 1 and function test 19. | inferred; a board photo of the reset line would settle it |
| 3 | The clock gate takes STEP in the two stepped modes and the clock otherwise: the print lacks the bar on M14 at that gate. | inferred from the mode table |
| 4 | Channel C is passed only for the duty period (owner's manual, features and specification 5). The control wire of that switch is not on the diagram; in the stepped modes C is continuous. With C patched to /2/VOLT a step is therefore lengthened by less than the factor the voltage suggests. | estimated; the missing wire or a measurement would settle it |
| 5 | Clock range: 0.0485 Hz (20.6 s a step) to about 123 Hz, 2.46 Hz at the centre; ramp from 6.1 V to -0.2 V on 0.22 uF. The ramp's end points are computed from the comparator's parts with assumed diode drops. Function test 26 (10 to 40 s at the slow end) holds. | computed; top speed not confirmed by a measurement |
| 6 | START/STOP jack threshold 2.5 V, and START/STOP held off in the stepped modes. | estimated |
| 7 | Step voltages +/-5.00 V (trimmed), +/-1 V range 0.1995 of that (R173 across R165), C 0 to +5 V, portamento 0.22 ms to 0.44 s. | exact (part values) |
| 8 | Multiple trigger: +5 V at rest, ground for the duty period; in the stepped modes it follows the STEP key (4.8 V at rest). | exact (part values) |
| 9 | Knob laws: the 36 voltage controls are linear, portamento is an A (audio) taper modelled as a two-slope curve. | taper curve estimated |
| 10 | Panel: positions measured in the front photo; the photo's lens distortion leaves about 4 units (of 1240) of doubt between the knob columns and the trigger jacks. Power switch and lamp left off. | measured |
| 11 | Additions (settings sheet, all off by default): start/stop with the host, clock from host tempo, a MIDI note presses STEP, MIDI notes out, semitone steps, both-plugs behaviour for the 24-step modes, drift, 10 V full scale. | by design |
| 12 | Outputs exceed full scale by design at 4 V (+5 V is 1.25). A host that clips its buses at full scale needs the 10 V setting. | by design; to be confirmed in Cubase |
| 13 | Rear panel additions (scales, patterns, polymeter, ratchets, chance, swing, morph, MIDI keys and MIDI out, clip export and import): defaults equal the hardware; state version 2 reads version 1 sessions. | by design; tested offline, not yet in Cubase |
| 14 | Out 4 and a second side-chain on the MS-50: whether Cubase routes a second side-chain bus is unconfirmed. | to be confirmed in Cubase |
