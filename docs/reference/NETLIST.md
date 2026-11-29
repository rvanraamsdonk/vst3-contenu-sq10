# How the circuit diagram was read

Service manual p. 4 (`circuit-diagram-300dpi.jpg`). Supplies: +/-15 V, and +/-7.5 V for the CMOS and the
references (trimmed to 7.50 V, VR46/VR47).

## Voltage channels
- A, B: per step a 100k linear pot across +/-7.5 V, selected by a CD4007 pair; summing amp 301k in, 301k
  feedback, trimmed (VR42, VR44) to +/-5.00 V. Range switch: R173 75k across the 301k feedback: gain 0.1995.
- C: 150k feedback and 301k to -7.5 V: 0 to +5 V.
- Portamento: R174 1k + VR40 2M (A) into C18 0.22 uF, follower: 0.22 ms to 0.44 s.
- Output switching: 4066 "H" (ASW, BSW) on when running or in a stepped mode and, in the 24-step modes, only
  for the current row; sum amp "F" at unity; 4066 "G" puts A and B (12-step modes) or the sum (24-step
  modes) on the two jacks. Each jack carries a switch for the other: a plug in B gives A its own row only,
  and the reverse (function tests 12 to 15).

## Clock
- Exponential converter: reference 7.5 V / 2.2M (the LINEAR IN jack replaces the reference when plugged);
  0.982 octaves per volt (R112 200k / R108 100k, R111 5.62k / R124 49.9); SPEED knob +/-7.5 V x 100/130;
  x2/VOLT and /2/VOLT jacks at unity; current limit about 2.5 mA (R125).
- Ramp on C10 0.22 uF from about +6.1 V down to about -0.2 V.
- DUTY: comparator, ramp against VR38 (R5 33k, VR38 100k, R6 100k: +5.38 to -1.06 V): about 11% to 100%.
- Clock lamp: on while the ramp is above 4.09 V; it runs when stopped too.
- Multiple trigger: +5 V (R142 2k, R139 1k from +15 V), pulled to ground for the duty period; in the stepped
  modes the STEP line (4.8 V at rest).

## Counter and logic
- Four 4027 toggles L1, L2, M1, M2 as a ripple counter; two 4028 decoders. Count 0 is step 12, counts 1 to 11
  are steps 1 to 11; counts 12 to 15 clear the counter.
- N1 (the row: A when set) is clocked when step 12 ends; N2 by N1.
- STOP = (mode 3 and N2) or (mode 6 and N2 and N1): one pass of 12, or of 24.
- Standby reset holds all six flip-flops while stopped in the continuous and one-time modes. A latch runs
  the clock flat out at the start until step 12 ends, so step 1 begins at once and at full length.
- RESET IN (Q23, Q19; rising edge, threshold about 2.42 V): step 1, and the row toggles.
- STEP key and jack: R117 100k pull-up, R118 1M / C8 0.01 uF (10 ms), comparator at 2.34 V.
- START/STOP: a flip-flop toggled by a contact to ground.
- TRIG OUT 1 to 12: open collectors, low for the whole of their step. A trigger output patched to RESET IN
  resets as its step ends: TRIG OUT n gives a sequence of n steps (function test 19).
- Analog mixer: OUT = IN 1 + IN 2.

Marks: values with "about" are computed from part values with assumed diode and transistor drops. The two
inferences and the open wire are rows 2 to 4 of `docs/QUALITY.md`.
