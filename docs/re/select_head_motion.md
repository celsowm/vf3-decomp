# Select-screen head motion

Evidence: the Normal Mode roster capture
(`extract/analysis/native_select_roster_retail/reference_ta.bin`, 940 TA lists).
Tools: `tools/select_head_motion.py` (per-list fits and `--verify`) and
`tools/select_screen_data.py` (base projection and light per head).

## What the capture shows

The panel head is `MKAO_<code>.POL` **slot 3** (hair and head) plus the face
(slot 1) and the eye meshes (slot 16). The port used to load only slot 1, so
the head showed without hair; it now loads slots 1, 3 and the eyelid slots 4-7.

For every list a head is drawn, one 3x4 projection fits the slot-3 vertices
to under 0.0001 px (maximum, per list). Between lists of one head:

| Quantity | Value | Evidence |
|---|---|---|
| Head turn | about model Z, **-6/65536 turn per list**, linear, through the model origin (translation column constant) | 12 of 12 heads; orthonormality error 0 |
| Light | ambient 0.65, vertical component 0.7071, azimuth turning **+262/65536 turn per list** in the head's frame | 8 heads exact (intensity error 0.0000); PAI, WOL, SAR within 0.03 |
| Blink | the face's eye patch (texture groups of 45 and 9 vertices) is absent for **9 lists**, always | AKI 280-288 and 322-330; WOL, JEF, RIK, TOU, JAC the same length |

The light orbits the head in the world at exactly 256 units per list (one turn
per 256 lists); 262 is that plus the head's own 6, because the fit is in model
space.

`python tools/select_head_motion.py <reference_ta.bin> --verify` predicts every
head list from its first one (spin + light) and prints the worst error per
fighter: projection 0.0000-0.34 px, light 0.0000-0.03, except **AIK 0.12** and
**LAU 0.79** (LAU's lighting is not explained by the model even on its first
list; its base light is unchanged from before).

## Accessories (Kage's mask and the rest)

The face (slot 1) and head (slot 3) are not the whole portrait. Other POL
slots are small meshes in their own local frame (slot 21 of `MKAO_KAG.POL`
spans +-0.065 units). `tools/select_screen_data.py` (`find_parts`) removes the
TA vertices the face and head explain, lifts the rest back into head space with
the head's projection and solves, per slot and texture group, the rigid
local-to-head map that sends the slot's vertices onto them (iterative closest
point, pairing by UV key). Other slots reuse a slot's UV keys, so the fit is a
trimmed ICP (each pass keeps the closest half of the pairs) and passes repeat
until nothing new is explained, removing the vertices each accepted part
explains. A part is kept only with at least 6 correspondences within 1e-5 head
units of the fit; accepted fits are exact (about 1e-7).

| Fighter | Slots drawn as parts (first-list pose) | Over the run |
|---|---|---|
| Kage | 21 (the mask) | rigid, exact |
| Shun (SUI) | 18, 20-23 (two instances each) and 26 | 26 rigid, exact; the others not re-measured |
| Aoi (AIK) | 17 (hair) | rigid, exact |
| Pai | 19 | swaying, 0.34 px |
| Wolf | 17, 18, 19 | swaying, up to 0.65 px |
| Sarah | 26, 27, 36-41 (36 and 41 twice) | 27 and 39 measured: up to 1.6 px over 7 lists |
| Jacky | 17-22, 24-36 | up to 2 px over 4 lists |

(Akira, Lau, Jeffry, Lion (TOU) and Taka-Arashi (RIK) need no part: their
hair is slot 3.)  `--verify` prints the
rigid/swaying split: a swaying part leaves the captured position as the list
count grows, so it moves relative to the head (hair, cloth). The port draws a
swaying part in its **first-list pose**; its motion is not recovered, so those
parts are a preview. Measured against the first-list pose over the captured
lists the drift is 0.3-0.7 px (Pai, Wolf), 1.6 px (Sarah, 7 lists) and 2 px
(Jacky, 4 lists); Pai's part turns about a fixed axis at exactly 1/65536 turn
per list, Wolf's moves irregularly. The windows are too short to extrapolate, and
the retail hair and cloth simulation is not ported (see boot_sdl_intro.md,
"Head attachments"), so Sarah's and Jacky's strands do not sway. Slots that still
give no fit are not drawn. `--verify`'s rigid/swaying split was last run
before the trimmed fit, so only the first four rows above were checked over the
whole run.

The port loads the whole POL a second time for heads with parts
(`select->scenes`), composes each part's map with the head projection and
turns the light into part space (`R^T l`).

## Timeline at a cursor change

Akira: last head list 357, no head for lists 358-381, Pai's head from 382,
already turning. Head-visible runs and the gap before each, in capture order:
279 (21 after the scene opens), then gaps of 24, 24, 24, 22, 22, 28, 26, 24, 26,
24, 30.

## What the port does

`src/host/native_port_select.c`: the head is drawn from the first list after
the gap, at the projection solved for that first list, turned by
`-6 * lists` units, with the light turned by `262 * lists` units. A blink shows
face slots `4 5 6 7 6 5 4 4 4` for nine lists.

## Preview parameters (not recovered)

- **Gap before the head appears**: 21 on entry (measured), 24 after a move
  (retail 22-30, state dependent). The select scene's own code was not located,
  so this stays a preview constant.
- **Blink schedule**: retail starts are irregular (Akira 1 and 43 lists after
  the head appears; other fighters differ). The port blinks 1 list after the
  head appears and every 42 lists, the only interval observed twice.
- **Ninth blink list**: the opening director's sequence is eight records
  (`4 5 6 7 6 5 4 4`); the capture hides the eye patch for nine lists, so the
  last slot is held one list.
- **Panel during the gap**: retail draws other items there (223-274 TA blocks
  per list); the port leaves the panel empty.

The eyes' gaze (`vf3_native_eye_matrix` with neutral turns) is unchanged; no
gaze motion was looked for in the capture beyond the blink.

## Reproduce

```powershell
gcc -Isrc/media tools/select_model_points.c src/media/pol.c src/media/pol_mesh.c -o build/select_model_points.exe
python tools/select_head_motion.py extract/analysis/native_select_roster_retail/reference_ta.bin AKI 279 330
python tools/select_head_motion.py extract/analysis/native_select_roster_retail/reference_ta.bin --verify
python tools/select_screen_data.py extract/analysis/native_select_roster_retail/reference_ta.bin src/host/native_port_select_data.inc
```

Head panel against Normal Mode checkpoint 315 (list 57), mean absolute RGB
error on the 8-bit scale: 9.83 at the matching age (10.04 before this change,
with the static head and without slot 3).
