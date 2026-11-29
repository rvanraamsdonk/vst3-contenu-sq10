# Sources

The service manual and schematics the build used are in `sources/` as received, for reference; they remain the
property of their publisher. The 1978 owner's manual and the photos it used are not in the repository. Order of truth: service manual (circuit diagram,
function tests), owner's manual, photos. There is no firmware: the unit has no processor. No hardware was available.

| File | Came as | SHA-1 (12) | Used for |
|---|---|---|---|
| `Korg_SQ-10_Service_Manual_newscan.pdf` | scan, 9 pages | 804bd684d81c | Circuit diagram (p. 4, one sheet; 300 dpi copy in `docs/reference/circuit-diagram-300dpi.jpg`): every part value in `core/Sq10Engine.h`. Function tests 3 to 39: the test list in `tests/core_tests.cpp`. Adjustment values (7.50 V supply, +/-5.00 V steps). |
| Owner's manual of 1978 (not in the repository) | scan, 18 pages (E/D/F) | 26b3badd4f33 | Features and specification (channel C passed for the duty period, clock range, jack levels), the mode table, the two set-up charts (programs "12 notes" and "24 steps from the keyboard"). |
| `Korg-MS-50-SCHEMATICS.pdf` | scan | 0056ca17e4dd | The companion's jack levels (Hz/V, OCT/V, trigger to ground), for the output scale and the MS-50 side-chain update. Not used for the SQ-10's circuit. |
| Front photo, 3000 x 1800 (not in the repository) | photo, straight front | 584fd853e6f9 | The panel: every position in `plugin/Layout.h` (measured by `tools/analysis/panel_measure.py`), colours, lettering. |
| Four close-up photos (not in the repository) | four close-ups | 1e449bab2092, 283b600eff87, 4f8620c73c4a, 71b095f69db6 | Knob, key, switch and jack detail; the six mode drawings (995); lamp colour when lit. |
| Small photo (not in the repository) | small photo | d90c451526b8 | Cross-check of the layout only. |

Not available: a recording or measurement of a real unit, the parts list page with tolerances.
