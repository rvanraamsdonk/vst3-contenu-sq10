# Contenu SQ-10

A VST3 instrument by Contenu (plus standalone app, and AU on macOS): an analog sequencer modelled on the
Korg SQ-10 of 1978, built from its circuit diagram. Its voltages leave the plugin as audio, so the sequence
can drive another channel's side-chain input: an MS-20 plugin, or the Contenu MS-50.

Each output is a stereo pair carrying two voltages, so one output is one two-wire cable. Cubase shows them by name:

| Cubase calls it | Left wire | Right wire | Plug it into |
|---|---|---|---|
| A + Trig (Out 1) | row A pitch | trigger: rests at +5 V, at ground while the note sounds | MS-50 side-chain 1 (EXT IN, EXT TRIG) |
| B + C (Out 2) | row B | row C | MS-50 side-chain 2 (EXT B, EXT C) |
| Mixer + Gate (Out 3) | analog mixer: MIX IN 1 + 2 | gate, 0 V / +5 V (the trigger turned over) | other synths that want a positive gate |
| Velocity + Wheel (Out 4, off by default) | velocity of the last MIDI note played in | mod wheel | any 0 to +5 V input; the sequence doesn't use it |

4 V is full scale (0.25 per volt, as on the MS-50); a setting changes that to 10 V. These are voltages, not
sound: route the SQ-10 channels to No Bus with faders at 0 dB, since any level change on the way changes the pitch.

In Cubase: load the SQ-10 and the MS-50 on two instrument tracks; for B and C, tick "B + C" in the SQ-10's
Activate Outputs; on the MS-50 turn side-chain on with source "SQ-10 A + Trig" (and "SQ-10 B + C" for side-chain 2);
then choose Patch for SQ-10 in the MS-50 menu.

The SQ-10 has no MIDI of its own: the plugin takes MIDI from a keyboard or clip for transpose, jump and step record,
and Out 4 turns it into voltage. Going the other way, the jacks "side-chain L" and "side-chain R" under the panel are
inputs: two voltages from another track into the SQ-10. You don't need them to play a synth.

## Additions (0.3.0)

The front panel stays the 1977 one. The REAR key in the bar opens a service panel: per-step ratchet,
chance, gate length and slide; row length and clock divide (polymeter), swing, mutate; scale and key per
row; 16 patterns with chaining; row tools; snapshots A/B with morph; MIDI clip drag-out and import.
The settings sheet adds MIDI keys (step, transpose, hold, jump, step record), pattern keys, MIDI out with
CC and pitch bend, Hz/V, and host clock divisions with swing. Menu > Help lists the details.
The program list has a group for each addition.
Every control is a host parameter (0.3.1), also each step's ratchet, chance, gate and slide, Transpose and
Restart, so automation and Cubase modulators reach them.

## Download

Ready-made builds for Windows and macOS are on the [releases page](https://github.com/rvanraamsdonk/vst3-contenu-sq10/releases/latest).
The website is at https://rvanraamsdonk.github.io/vst3-contenu-sq10/.

## Build

- Windows: `build.cmd -Setup` once, then `build.cmd`; `build.cmd -Auto` builds each push to main.
- macOS: `./build.sh` (VST3, AU, app, installed for this user).
- Core only: `cmake -B build -DSQ10_BUILD_PLUGIN=OFF && cmake --build build && ctest --test-dir build`.

The owner's manual is `docs/SQ-10-Manual.pdf` (source in `docs/manual`); it is built into the plugin and opens from its menu.
`docs/SOURCES.md` lists what it was built from, `docs/QUALITY.md` what is estimated or open,
`docs/reference/NETLIST.md` how the circuit diagram was read.

## Licence

GNU Affero General Public License v3 (`LICENSE`). JUCE is used under the same licence; the fonts are under
the SIL Open Font License (`third_party/`). The service manual and the circuit diagram in `sources/` and
`docs/reference/` are included for reference only and remain the property of their publisher.

Contenu SQ-10 is an independent instrument. Korg and SQ-10 are trademarks of their owner; this project is
not affiliated with or endorsed by Korg.
