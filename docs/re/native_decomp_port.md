# Native source-level port plan

## Product boundary

The shipped program is a native C port. It does not boot the Dreamcast image,
run guest instructions, dispatch generated instruction adapters, or emulate the
REIOS/GD-ROM loader. The physical disc is used offline to extract assets once.
The resulting asset pack is sufficient to run the program.

The executable image and reference emulator may be used only as offline
reverse-engineering evidence. Each shipped gameplay subsystem must be a
readable C reconstruction of recovered behavior; generated instruction
adapters, a guest CPU, and emulator state cannot provide runtime behavior. The
old `vf3sdl` boot/disc bundle is opt-in (`VF3_NATIVE_ASSETS=ON`) and is not
built by the default port workflow.

## Fight status (2026-12-25)

Normal Mode is the retail ladder (`src/native/arcade.c`): eight opponents by lot,
then Dural, with retail costumes, stages, CPU level and round rules; the screens
between matches are previews. Every match runs in the translated retail tick when
the local snapshot of that pair exists, with the choice of moves and the CPU AI
in readable C ([engine notes](port_engine.md)). The rest of this section is the
port's own fight, used otherwise. Dural is drawn with her environment-mapped
metal texture; the headwear of some second colours is not ported.

The retail CPU decision code, Akira and Wolf dashes and catches, strike travel,
body push-apart and Pai's P,P,P,back+K with its reactions are in `vf3port`.
Guard follow-up, get-up, most reactions and moves, jump and crouch are not.
Verified and missing parts: [CPU AI notes](cpu_ai_recon.md).

**Open conflict with the product boundary:** these features read tables from
`1ST_READ.BIN` at run time, which the asset pack excludes. Without the file the
preview behavior stays. Before release, either extract those tables into the
pack or change the boundary above.

## Milestones

1. **Asset pack (done):** pack the once-extracted game data into a portable,
   deterministic archive. Exclude `1ST_READ.BIN`, `SNDDRV.BIN` and
   `RELOAD.BIN`. Preserve asset names and bytes so the native C readers load
   POL, TEX, MT, DTPK and other data. Runtime builds consume this archive.

2. **Native runtime shell (done):** `vf3port` is a separate SDL3 executable
   linked only to `vf3nativeview`, `vf3nativegame`, `vf3assetpack`, and SDL3.
   It loads the Akira preview and the proven Jacky selector-entry-1 POL/TEX
   source plus ST01/ST01_E stage from VFA, starts directly in the fixed
   matchup, and reads keyboard/gamepad input. Jacky still renders as one
   unposed attachment while the remaining selector sources and native pose
   generation are integrated. Its fight updates now use SDL's performance
   counter at a fixed 60 Hz cadence, independent of render rate; the host caps
   one elapsed interval at 250 ms after a pause and carries one-shot attacks,
   Start, and rematch presses until the next simulation tick. Start and
   rematch trigger once per press, even when held across ticks. Fighter
   positions interpolate between completed ticks for smoother rendering. The
   executable has no link to `vf3core`, `vf3sdl`, the SH-4 dispatcher, or
   device services.

3. **Asset-to-scene C path (scene parser and render gate done):**
   `src/media/pol_mesh.c` resolves tagged AKI/JAC/ROB_WO2/ST01/ST01_E models into
   ordinary C vertices, triangle indices, mesh texture slots, bounds metadata,
   and per-model rows retaining the source POL slot, byte span, and mesh range.
   The POL reader also bounds every nonzero fighter slot, tagged or untagged;
   aliases share a byte span and untagged entries remain raw pending evidence
   for their part/rig meaning. Full-span scans found no exact direct pointers
   between the untagged records and tagged model starts; an encoded index map
   or external lookup table is still needed. `tools/pol_index_map_scan.py` also
   searched untagged spans for compact aligned u8/u16/u32 runs: Jacky has no
   qualifying run at lengths 23, 31, or 43; Akira has one short, unaligned
   record-like run, which does not identify a rig map. The search does not
   exclude compressed or indirect mappings. The adjacent matrix setup indexes
   a 32-byte row table with the live selector and applies the row's two angle
   fields through `FSCA`/`FTRV`; this identifies a matrix-building path but
   still does not map its output to any POL part.
   `src/media/pvr_texture.c` decodes twiddled and non-mipmapped VQ textures.
   `src/native/fighter_view.c` renders these scenes in SDL. Fighter meshes are
   submitted far-to-near by their local Y center because SDL's 2D renderer has
   no depth buffer. Parser tests check actual assets and malformed ranges;
   `vf3nativeviewtest` draws the stage and fighters from the VFA archive with an
   offscreen renderer. The source slot identities are available for later part
   selection. The stage renderer now projects X/Z floor depth through a low
   perspective camera. Camera framing, environment/background completion, and
    fighter part transforms still need visual correction. The preview accepts
    repeated `--slot` values for visual comparison and now has separate
    `--aki-slot` / `--jac-slot` selectors plus sorted slot contact sheets.
    The old contact-sheet previews use `MKAO_AKI.POL` and `MKAO_JAC.POL`;
    Jacky's slot overlays and the sequential slots-17–39-to-bones-0–22
    hypothesis remain rejected. The native host now uses `MKAO_WO2` slot 3
    for the exact source meshes found at live selector entry 1; it still lacks
    the other parts and transforms.

   The native blockout accepts Virtua Fighter's Punch+Guard throw chord and
   Punch+Kick+Guard low-throw chord, as well as the existing one-button throw
   shortcut. Both chords currently enter the same blockout throw action; the
   low-throw opponent-state check and separate VF3 throw tables are still part
   of the recovered fight-rules work. The native blockout interprets player
   left/right input toward or away from
    the opponent, converting it into stage X with the current facing. Controls
    therefore stay consistent after fighters cross. Up/down still move along
    stage depth. These control and movement rules remain provisional until the
    player-controlled fight path is captured.

    States 47 and 48 identify the actual draw data for the kind-7 actor at
    `0x0C20138C`: its 16 populated selector entries produce 44 live nodes, and
    every node matches POL positions, non-position attributes, center, and
    radius exactly. Entry 1 maps to `MKAO_WO2`/`MKAO_WOL` slot 3 meshes 0–4;
    the other entries map to `ROB_WO2` slots 35–62. The complete selector map
    and reproduction command are in `docs/re/evidence_tools.md`. The Akira
    control still matches `MKAO_AKI`/`MKAO_AK2` slot 3. The focused live
    texture-header comparison leaves both MKAO variants compatible. A new
    `tools/pvr_asset_match.py` scan finds exact copies of all five candidate
    texture payloads at the live VRAM addresses in the older P3 frame-300 dump.
    WO2 and WOL use different descriptor indices, but those payloads are
    byte-identical at the addresses used by this attachment. This supports
    WO2 as a content-equivalent source for these meshes; the captured dump does
    not identify which file the running game selected. Details are in
    `docs/re/evidence_tools.md`.

    The kind-0 Akira selector map is now retained in
    `src/native/akira_parts.c`. Comparing every live entry against the tagged
    POL set in states 47 and 48 finds the same source slots in both captures:
    entry 1 uses `MKAO_AKI` slot 3 (seven meshes), while the other 15 populated
    entries use `ROB_AKI` slots 35–62 (25 meshes total); entries 5 and 9 are
    empty. `tools/selector_asset_audit.py` makes the two-capture comparison
    repeatable. The map narrows which assets the native renderer must load,
    but it does not provide the live attachment transforms, so gameplay still
    draws the current unposed Akira preview. The command and evidence limits
    are recorded in `docs/re/evidence_tools.md`.

    `src/fight/fighter_refresh.c` and `src/fight/scene_link.c` prove the
    attachment transform relation for all 16 populated entries. The ordinary
    second pass loads matrix `actor + 0x180 + 64 * i` before dispatching its
    selector; the first pass loads that same row for special entries 1, 14,
    and 17 before dispatching their selector fields. Indices 5 and 9 are empty
    in these captures. The live `+0x180` rows therefore supply direct
    transforms for every mapped mesh, while the `+0x7c0` 23-bone table and the
    63 MT channels still need a proven connection to the native pose evaluator.

    The earlier matrix-to-vertex comparison applied captured matrices before
    comparing against the live node's raw vertices. `src/fight/display_list.c`
    applies XF during submission, after those raw nodes are read, so that test
    compared different pipeline stages and does not disprove the exact source
    matches. `src/native/fighter_view.c` now exposes
    `vf3_fighter_view_draw_model_attachment`, which applies one same-index row
    from an 18-row attachment table to a selected POL slot. The native view
    also exposes `vf3_fighter_view_draw_model_attachment_scene`, which composes
    a supplied scene matrix with the selected attachment row. It does not fetch
    the matrix at `0x0C2A5F60` from guest state. The offline tool
    `tools/native_attachment_preview.c` exercises that native composition path
    and renders the base plus all 15 mapped ROB_WO2 attachments from exported
    state-47 matrices. `src/native/wolf_parts.c` now owns the full 18-entry
    selector table and a reusable draw routine; the preview uses that same
    routine for its default composition. This removes the duplicate hardcoded
    attachment list from the diagnostic executable. The Jacky draw routine
    gathers the selected meshes from both POL packages and sorts all 44 by
    transformed mesh-center depth before submission. `src/native/akira_parts.c`
    now provides the same native draw path for Akira's 32 selected meshes from
    `MKAO_AKI` and `ROB_AKI`; the offline preview accepts `--fighter akira` to
    inspect that composition. Both APIs consume caller-supplied attachment
    matrices, and the host still has no native pose matrix source, so neither
    multipart path is wired into gameplay. Captured matrices remain offline
    preview inputs. The scene-matrix view now uses the stage renderer's
    low-camera basis and perspective distance, centered on the actor root; it
    still omits full world placement. This remains a renderer-path diagnostic,
    not a pose-playback gate.
    The scene reader now accepts ROB_WO2's `0xffffffff`
    untextured-mesh marker, and the SDL view submits those meshes without a
    texture. Its 64 tagged slots contain 122 meshes, ten of them untextured.
    Native pose generation remains open. No captured matrices or generated
    guest state are baked into gameplay.

    `tools/flycast_attachment_matrices.py` now exports an actor's 18 rows and,
    optionally, the scene matrix at `0x0c2a5f60` as reusable offline matrix
    files, alongside selector IDs and relative translations. The Jacky actor
    at `0x0c20138c` has unit-length matrix bases
    in both retained states 47 and 48, but its attachment translations differ
    substantially between them. These are live pose transforms, not static
    model offsets; the capture is useful for previewing the matrix path but
    cannot seed the native runtime. The export command and report are in
    `docs/re/evidence_tools.md`.

    The 18 attachment rows and 23 bone rows from state 47 are not identical
    transform tables: the attachment bases are unit length, while the bone
    bases vary in scale. `tools/pose_matrix_correspondence.py` makes a
    repeatable normalized comparison; its best direct row pair still differs
    by 36.3 degrees on at least one basis axis in state 47 and 47.5 degrees in
    state 48. A computed relationship between the tables remains open.

    A 600-frame write trace from state 47 narrows the producer chain. The
    helper `0x8C074854`, already readable as `vf3_vec_offset3_entry`, adds the
    actor vector at `+0x1488` to its position and to the translations in the
    25 matrix rows from `+0x180` through `+0x7C0`. The trace also shows writes
    to the actor's anchor vectors at `+0x1F14` from the existing point-transform
    helper `0x8C03B450`, and 42 float-to-halfword conversions from `+0x1D58` to
    `+0x1F50` at `0x8C09D590` (`small_leaves.c`). The unresolved orchestration
    body `0x8C09EAF2` calls the readable `aim_frame` twice with row bases at
    actor `+0x200` and `+0x300`, then calls `aim_frame_b` with an actor
    argument at `+0x480`. These are useful inputs to the attachment table,
    but the native runtime still lacks the action state and motion-to-part
    mapping needed to produce them.

    A clean SH-4 disassembly confirms that this orchestration selects a
    per-kind record from `0x0C10D3C4` using actor byte `+0x61`, with a 108-byte
    stride, before the three aim-frame calls. `tools/native_pose_type_table.py`
    exposes those records for offline review. The kind-0 and kind-7 rows used
    by the fixed native Akira/Jacky matchup contain repeated float parameters.
    The orchestration passes float3 bases at record offsets `+0x18`, `+0x24`,
    and `+0x3c` to the two `aim_frame` calls and `aim_frame_b`; these constants
    are now available in `src/native/pose_data.c`. Other record fields and
    their actor inputs remain unclassified, so the data module does not yet
    produce attachment matrices.

    `tools/mt_pose_capture_compare.py` compares actor-relative dword ranges as
    well as the 18 selector attachment rows. Its repeatable `--actor-range`
    option shows that the three endpoint spans passed to the aim-frame calls
    (`+0xCC`, `+0xFC`, `+0x15C`) do not change during any of the four retained
    `0x8C09EAF2` specimens. The builder's nearby state does change: cases 1, 2,
    and 4 update 31–32 words at `+0x640`, 12 words at `+0x740`, 4–12 words at
    `+0x1F20`, and 1–3 words at `+0x22E8`; case 3 leaves those ranges
    unchanged. The 63 MT channels, 23 output bone matrices, cached-pose records,
    and `+0x1F60` span stay unchanged in all four. This separates stable call
    inputs from state written during the orchestration but does not identify
    the fields' meanings or provide the action-to-motion relationship. The
    report is reproducible with the command in `docs/re/evidence_tools.md`.

    The attachment table starts at actor `+0x180` with a `0x40`-byte row
    stride, so the two `aim_frame` destinations begin at rows 2 and 6. Each
    `+0x100` watched region contains four rows. In the retained 600-frame
    trace, those regions each have 356 writes over 64 addresses; the `+0x480`
    region has 280 writes over 64 addresses. The main writer is the matrix
    copy/store sequence at `0x0C03B56C` and `0x0C03B62E`; the translation
    helper writes the final three words of each row. These are address and
    writer observations, not a recovered action-to-bone mapping.

    A 30-frame watch of the same state over actor `0x0C20138C` adds a sparse
    matrix view: 684 total memory records, with 96 writes at
    `0x0C03B56C` (`matrix_copy`) and three at `0x0C0B1A04`. The six complete
    4x4 outputs begin at actor offsets `+0x880`, `+0x900`, `+0x9C0`,
    `+0xA40`, `+0xB40`, and `+0xBC0`. `pose_trace_report.py` now accepts
    repeated `--export-row` offsets so this non-contiguous layout can be
    exported without an ad-hoc binary script.

    Comparing those rows with the same actor's frame-1 bone table gives
    zero-degree normalized basis candidates for sparse rows 0–5 against bone
    rows 2, 4, 7, 9, 13, and 15. Their X/Z translations agree; the Y values
    differ by 0.000–0.138. A longer trace also contains two complete matrices
    at `+0xC80` and `+0xD00`, with candidate matches to bone rows 18 and 20.
    Because FA20 records have no frame timestamps, that longer run cannot say
    which update emitted those two rows. This narrows the matrix-copy path to
    selected bone transforms but still does not map them to POL slots. Reports
    and raw exports are under
    `extract/analysis/pose_actor_writes_s47_*_v1*`.

    Filtering the 90-frame trace to the source-load/store PCs `0x0C03B568` and
    `0x0C03B56C` shows eight complete word-for-word copies within the 23-row
    matrix span: `+0x840 -> +0x880`, `+0x8C0 -> +0x900`, `+0x980 -> +0x9C0`,
    `+0xA00 -> +0xA40`, `+0xB00 -> +0xB40`, `+0xB80 -> +0xBC0`,
    `+0xC40 -> +0xC80`, and `+0xCC0 -> +0xD00`. Each destination is the
    following 64-byte row. This explains the matching basis candidates as
    copies of adjacent rows; it adds no selector-to-POL mapping. The decoder's
    repeatable `--pc` filter reproduces these accesses without a one-off trace
    parser:

    ```powershell
    python tools/mem_trace_decode.py `
      extract/analysis/pose_actor_writes_s47_90_v1.bin `
      --pc 0x0c03b568 --pc 0x0c03b56c `
      --watch-range 0x0c201b4c:0x1000 --limit 0
    ```

    `tools/pose_trace_report.py` now summarizes selected trace fields by
    writer PC, accepts explicit labels for readable source instructions,
    prints each address's last observed value with `--values`, and can export
    matrices from the last store to each word. The export is not an atomic
    snapshot because the trace has record order but no frame timestamps:

    ```powershell
    python tools/pose_trace_report.py `
      extract/analysis/pose_orchestration_outputs_s47_600_v1.bin `
      --actor 0x0c20138c `
      --field row_0200:0x200:0x100 `
      --field row_0300:0x300:0x100 `
      --field row_0480:0x480:0x100 `
      --pc-label 0x0c03b56c:matrix_copy `
      --pc-label 0x0c03b62e:matrix_store `
      --out extract/analysis/pose_orchestration_outputs_s47_600_v1_report.json
    ```

    Reproduce the field trace and summarize its writers with:

    ```powershell
    python tools/mem_watch.py `
      extract/analysis/flycast_pose_capture_s26_v1/data/vf3_47.state `
      --watch-range 0x0c2032a0:0xc8 `
      --watch-range 0x0c202734:0x10 `
      --watch-range 0x0c202814:0xc `
      --emulator tools/emu/flycast-build/flycast_v3.exe `
      --out-dir extract/analysis `
      --name pose_builder_fields_s47_600_v1 --frames 600
    python tools/mem_trace_decode.py `
      extract/analysis/pose_builder_fields_s47_600_v1.bin `
      --watch-range 0x0c2032a0:0xc8 `
      --watch-range 0x0c202734:0x10 `
      --watch-range 0x0c202814:0xc `
      --writes --summary --limit 0
    ```

4. **Character motion (stream decode landed; not playable yet):**
   `src/media/mt.c` reads the MT slot table and record spans; `tests/mt_asset_replay.c`
   checks all 91 MT assets from VFA (209,925 slot references). The native C
   path now resolves the runtime's one-based motion ID into packed opcodes,
   counts, key times, and bounded float tuples. Representative MTAKIJAC motion
   `0x41A` and MTJACLAU motion `0x956` are evaluated directly from VFA bytes.
   `src/fight/mt_play.c` remains the readable 63-channel reference evaluator;
   `src/native/motion.c` evaluates the same bounded slices without guest
   addresses. It also exposes the recovered `0x8C09D590` conversion from a
   42-float source span to the actor's 42 stored halfword fields, using SH-4
   truncation toward zero and the low 16 bits. The guest reads that span at
   `r4+0x1D58` and writes at `r4+0x1F50`. Disassembly shows `0x1D58` is 21
   floats after the evaluator's `r4+0x1D04` output, so these inputs are
   channels 21–62. `vf3_native_motion_eval_pose_fields()` now composes the
   native evaluator with this suffix conversion, and `vf3mtmotiondump` can
   print both through `--pose-fields`. This closes the evaluator-to-packed-
   field link; those fields are still not assigned to joints or POL parts.
   Inspect both outputs with:

   ```powershell
   build/vf3mtmotiondump.exe build/vf3_assets.vfa MTAKIJAC.BIN `
     0x41A 90 0 1 --pose-fields
   ```

   The capture comparator's `--pose-fields` mode in
   `tools/mt_capture_eval_compare.py` compares the native packed suffix with
   the captured halfwords and separately checks the captured source-to-
   destination FTRC conversion, which matches all 42 fields in the recorded
   case.
   The comparator passes the exact captured Q8 phase; use `--phase-q8` to
   override it. Reproduce the case with:

   ```powershell
   python tools/mt_capture_eval_compare.py `
     extract/analysis/fifth_leaf_dev_v6_cases `
     --entry 0x8c09f036 --case 1 --asset MTAKIJAC.BIN `
     --vfa build/vf3_assets.vfa --dump build/vf3mtmotiondump.exe --pose-fields
   ```
   The orchestration call `0x8C09EAF2` was also reobserved from the retained
   s29 pose-chain run using `tools/oracle/native_pose_orchestration_watch.txt`.
   Its four complete cases cover actors `0x0C1FEFE4` / `0x0C20138C` at motion
   IDs `0x2A9` / `0x953`. In all four, the 63-float block at `+0x1D04` is
   unchanged across the call, the joint-record area at `+0x180` changes, and
   the bone matrices at `+0x7C0` and cached records at `+0xE00` remain
   unchanged. The 42-float span at `+0x1D58` and its halfword destination at
   `+0x1F50` are unchanged too; each of the 42 destination words matches the
   same-index FTRC result. This locates a joint-record update stage between
   motion evaluation and the separate bone-matrix builder. It does not prove
   how the evaluator's 63 values map to that stage or to POL parts.

   The wrapper that closes this stage is readable C as well:
   `src/fight/pose_post.c` implements `0x8C09F432` and its quantiser
   `0x8C09F500` - five point clamps around two quantisations of the channel
   block. It reads the actor's band words at `+0x3E`, `+0x1FB0`, `+0x1FAC`
   and `+0x1A00`, the kind byte at `+0x61` and the literal pool at run time,
   and writes the two destination triples at `+0x233C` / `+0x2342`. The port
   is proved against the retained generated translation (55 differential
   cases) and against the four-case s29 corpus (`4/4`, including runs that
   serve only the wrapper and only the quantiser). See
   `docs/re/pose_post.md`.

   `tools/mt_pose_capture_compare.py --pose-fields` now reports those two
   42-field spans and their per-index FTRC agreement for a selected case or a
   corpus summary. Reproduce the captured result with:

   ```powershell
   python tools/oracle/reobserve.py `
     --batch-dir extract/analysis/native_pose_chain_s29_v1 `
     --children tools/oracle/native_pose_orchestration_watch.txt `
     --run s29 --watch-mode children `
     --emulator tools/emu/flycast-build/flycast_v3.exe `
     --out extract/analysis/native_pose_orchestration_s29_v1
   python tools/mt_pose_capture_compare.py `
     extract/analysis/native_pose_orchestration_s29_v1 `
     --entry 0x8c09eaf2 --actor-register r4 `
     --summary --per-case --pose-fields
   ```

   `src/native/motion.c` now also contains the native Z-Y-X Euler matrix
   primitive used by the readable engine's `0x8C09D480` path. It uses the
   recovered 65,536-units-per-turn convention and returns a column-major
   rotation matrix. The primitive is ready for pose reconstruction, but is not
   assigned to any field group or model part yet.

   Natural s29 strike-input tracing now observes two independent
   motion transitions (`0x63E` to `0x2A9` at cycle 160, and `0x3F5` to `0x953`
   at cycle 64); their captured mounted streams each match 13 extracted MT
   packs exactly. This confirms motion-row availability in the asset set, but
   duplicate pack matches do not identify the fighter/action, and the
   post-processed channels still lack a proven POL-part mapping. Differential
   and mutation gates cover interpolation, cycle wrap,
   zero-key streams and sign-bit behavior. Still open: action-to-motion IDs,
   the runtime cycle source for native actions, channel-to-POL part mapping,
   and pose updates. Minimum clips: idle, walk, guard, attack, hit, knockdown
   and recovery. Gate: those clips advance from VFA assets and both fighters
   face, approach and animate independently without guest memory or adapter
   dispatch. The evaluator also rejects a zero-duration keyframe interval
   with an explicit error and leaves the output array unchanged, so a bad
   cycle/phase pair cannot feed a non-finite value into a future pose path.

   The reusable `tools/oracle/native_motion_input_sweep.py` screens one input
   mask per replay and can inject it into the full strike-input schedule. The
   isolated masks did not reach the watched update. In contextual mode, the
   unmodified schedule reproduced motions `0x2A9` and `0x953`; replacing its
   input with `0x21` at frames 75–89 or `0x12` at frames 15–29 kept the same
   two captured samples. The result does not assign actions, so action-to-motion
   IDs remain open.

`tools/native_motion_corpus_audit.py` now inventories these retained run
manifests and watched `.cases` files without replaying the emulator. Its audit
of `native_motion_action_controls_v4` confirms all five 600-frame runs had
zero watched calls; the s29 baseline and `0x12` contextual replay each retain
the same two samples (`0x2A9`, `0x953`). This is a reusable evidence check,
not a motion/action mapping:

```powershell
python tools/native_motion_corpus_audit.py `
  extract/analysis/native_motion_action_controls_v4 `
  extract/analysis/native_motion_action_probe_s29_v4 `
  extract/analysis/native_motion_context_s29_v4 `
  --baseline extract/analysis/native_motion_context_s29_v4/baseline/f_8c0ad1b8.cases
```

   `tools/native_motion_input_probe.py` now watches the actor motion ID, phase,
   and loop length directly while applying timed frame-clock input pulses. On
   2026-11-06 it replayed state 47 for 180 frames with masks `0x4`, `0x2`,
   `0x1`, and `0x8` against actors `0x0C1FEFE4` and `0x0C20138C`. Flycast's
   log confirms each mask reached the pad as its active-low kcode. The actors'
   motion IDs stayed `0x83C` and `0x60F`; the watched fields show no writes to
   either motion-ID halfword during the replay. This did not yield a controlled
   action transition. A 900-frame instruction trace from the same state hit
   fight workers `0x0C073C2A` (84), `0x0C068F86` (192), `0x0C069078` (617), and
   the MT evaluator `0x0C09D6E0` (336), but never hit `0x0C0AD1B8` (0). A
   separate 1,791-frame strike-script replay also left both motion IDs
   unchanged while their phase fields advanced. State 47 is an active
   autonomous fight/demo path, not a player-control capture; this does not
   establish whether the controls work in a user-started round.
    The saved Jacky actor has motion `0x60F`, raw `+0x3E` frame field `15`, and
    cycle `90`. `tools/mt_state_match.py` now reports that frame field with the
    motion and cycle, resolves the mounted record, and finds exact
    opcode/count/time/tuple matches in 90 of 91 extracted MT packs (29 counts,
    99 key times, 1,688 tuple bytes). This validates the retained motion row,
    but the many aliases do not identify its character/action label or map its
    channels to parts. Reproduce the match with:

    ```powershell
    python tools/mt_state_match.py `
      extract/analysis/flycast_pose_capture_s26_v1/data/vf3_47.state `
      --image extract/exe/1ST_READ.unsc.bin `
      --actor 0x0c20138c --assets extract/gamedata
    ```

   The raw capture is retained under the ignored
   `extract/analysis/native_motion_input_probe_s47_v1/` directory. Reproduce
   it with:

   ```powershell
   python tools/native_motion_input_probe.py `
     --state extract/analysis/flycast_pose_capture_s26_v1/data/vf3_47.state `
     --emulator tools/emu/flycast-build/flycast_v3.exe `
     --out extract/analysis/native_motion_input_probe_s47_v2 `
     --frames 180 --actor 0x0c1fefe4 --actor 0x0c20138c `
     --pulse 15:30:0x4 --pulse 45:60:0x2 `
     --pulse 75:90:0x1 --pulse 105:120:0x8
   ```

   The new `tools/native_motion_timeline_probe.py` adds timestamped state
   samples to a saved-state input replay; `tools/native_motion_timeline_compare.py`
   compares the actor fields at matching frames. On state 29, the two `0x2A9` /
   `0x953` samples at frames 900 and 1050 also occur in the all-neutral replay.
   A repeated neutral run also reaches `0x61C` at frame 585. A matched pulse
   comparison diverged in both actors at frame 569, before its frame-570 input
   began; `--intervention-frame` now flags such drift. These replays do not
   support an input-to-motion assignment. Full report and commands:
   `docs/re/mt_fields.md`.

   The timeline probe also accepts `--include-pose`; it writes a
   `pose_timeline.jsonl` sample beside the ordinary report with all 63 raw
   channels, 42 packed pose fields, 18 attachment rows, and 23 bone rows for
   each actor at each checkpoint. Non-finite matrix values retain their raw
   float bits. This makes multi-frame channel-to-pose comparisons reproducible
   without assigning any channel or row to a named bone or model part.
   A 14-frame capture from state 47 on 2026-11-07 remained frozen: the motion
   phase, 63 channels, 42 packed fields, all 23 bone rows, and all 18
   attachment rows stayed unchanged across 13 same-motion frame pairs.
   `tools/native_pose_channel_correlate.py` confirmed there was no dynamic
   input to correlate. This is consistent with the missing action-update hit;
   it does not establish the channel-to-matrix mapping. Reproduce the report
   from the retained capture with:

   ```powershell
   python tools/native_pose_channel_correlate.py `
     extract/analysis/native_motion_pose_s47_dense_v2/pose_timeline.jsonl `
     --table both --feature both --minimum-dynamic-pairs 1 `
     --output extract/analysis/native_motion_pose_s47_dense_v2/channel_correlation.json
   ```

   The timeline probe now also accepts `--include-joints`, which writes a
   `joint_timeline.jsonl` containing the 23 variable-stride 64-byte record
   prefixes, their actor offsets, the 63 postprocessed channel values, and the
   motion fields at each checkpoint. `--sample-range START:END:STEP` adds
   sparse half-open frame ranges; setting `--checkpoint` beyond the run length
   keeps only those selected snapshots. The new reusable
   `tools/native_joint_channel_correlate.py` ranks channel-change versus
   float-word-change correlations while requiring motion ID, cycle, descriptor
   pointer, and mounted-record pointer to remain constant across each pair.

   On a 2026-11-07 neutral replay from state 29, five-frame samples across
   frames 840–1110 gave 6 dynamic phase pairs for Akira `0x2A9` and 11 for
   Jacky `0x953`. With a ten-pair minimum, neither actor had a candidate. At a
   three-pair minimum the report found exact-looking linear fits, but only over
   3–6 pairs and across several repeated joint offsets. Those are insufficient
   to assign channels to joints; repeated runs from this savestate also did
   not preserve the same later motion transitions. The evidence tool now
   prevents cross-motion aggregation from manufacturing the earlier high
   correlations, but pose playback is still blocked on a stable, sufficiently
   sampled channel-to-joint and joint-to-POL mapping.

   A follow-up resumed the saved state at frame 960 (Jacky `0x953`) for 60
   frames with one-frame checkpoints. All 59 snapshots retained the same
   motion, cycle, descriptor, and record pointer, but phase stayed at `10/256`;
   there were zero dynamic phase pairs and therefore no channel candidates.
   That checkpoint does not advance the animation when resumed, so its motion
   ID alone is not evidence of a live clip. The timeline and no-candidate
   report are retained under
   `extract/analysis/native_motion_pose_jacky_953_1f_v1/`.

   ```powershell
   python tools/native_motion_timeline_probe.py `
     --state tools/emu/flycast-build/data/vf3_29.state `
     --frames 1150 --checkpoint 1150 --sample-range 840:1115:5 `
     --image extract/exe/1ST_READ.unsc.bin `
     --actor 0x0c1fefe4 --actor 0x0c20138c `
     --include-joints --out extract/analysis/native_motion_pose_s29_joint_dense_v1
   python tools/native_joint_channel_correlate.py `
     extract/analysis/native_motion_pose_s29_joint_dense_v1/joint_timeline.jsonl `
     --max-gap 5 --min-pairs 10 `
     --out extract/analysis/native_motion_pose_s29_joint_dense_v1/joint_channel_correlation_tracks.json
   ```

   State 29's later checkpoint also stayed frozen when sampled every frame:
   across frames 840–899, Akira remained at phase `30/256` and Jacky at
   `29/256`. State 47 and state 48 provided advancing captures instead. Each
   was replayed for 600 frames and sampled every 10 frames from 30 through
   580; `native_motion_window_rank.py` selected windows with 8–11 changing
   phase pairs. Combining both captures in `native_joint_channel_correlate.py`
   found a repeatable Jacky lead from channel 1 to word 13 at actor offsets
   `+0x180` and `+0x440`: four distinct tracks across motion IDs `0x05C8`,
   `0x060F`, and `0x0B1C`, median absolute correlation `0.9998` and median
   normalized fit RMS `0.0207`. This is still only a correlation: the words'
   meanings, the record-to-bone relationship, and the joint-to-POL mapping are
   unknown. No runtime pose mapping was wired from this result, so the native
   renderer remains unposed pending those links. The capture timelines and
   combined report are retained under
   `extract/analysis/native_motion_pose_s47_joint_10f_30_600_v1/`,
   `extract/analysis/native_motion_pose_s48_joint_10f_30_600_v1/`, and
   `extract/analysis/native_motion_pose_s47_s48_joint_correlation_v1.json`.
   `tools/native_pose_timeline_extract.py` now rebuilds the pose timeline
   offline from an existing motion CSV and its saved checkpoint states. On
   the same Jacky captures, direct packed-field-to-bone rotation fits remained
   poor: state 47's best candidate had 50.103 degrees angle RMS and 71.936
   degrees orientation RMS; state 48's best had 43.844 and 74.487 degrees.
   This rejects the direct pose-field-to-world-bone interpretation for these
   samples, but does not rule out hierarchy composition or an intermediate
   joint-record transform. The offline pose timelines and reports are retained
   beside each capture as `pose_timeline_offline_jacky.jsonl`; the state 47
   bone report is `pose_channel_correlation_offline_jacky_bones.json`, and the
   state 48 full report is `pose_channel_correlation_offline_jacky.json`.

   A longer 1,799-frame replay from state 47 sampled both actors every 20
   frames and exposed six distinct Jacky motion tracks. Disassembly of
   `0x8C09DA72` shows a separate path before attachment construction: it walks
   seven vec3s from actor `+0x1D04`, writes seven vec3 outputs beginning at
   `+0x1EFC`, optionally subtracts the first input vec3 under actor flag
   `0x20000000`, and transforms each result by the actor yaw and translated
   position. It also applies a mode-specific Y offset (mode 11 subtracts
   `0.055`) and can zero a point's Y under the global/action flag condition.
   The `0x8C03C880` setup rebuilds the rotation from the actor's halfword at
   `+0x1E`; the matrix's prior orientation is not used. A targeted read of
   case 1 in `native_pose_orchestration_s29_v1` confirms all 21 output words
   change, while the 21 source words do not. Recomputing the yaw rotation and
   mode offset matches all seven captured output vectors to float rounding.
   `src/native/motion_vectors.c` now builds this affine transform directly
   from yaw, position, mode and the `+72` flags, then transforms the seven
   points with the actor-origin and Y-suppression conditions explicit. The
   timeline extractor retains the source channels and outputs.
   `tools/native_motion_vector_fit.py` remains useful for samples where the
   channel relation is less direct, but it is not evidence for attachment
   assignments. The helper is not yet wired into gameplay because the
   seven-point-to-attachment flow and the upstream motion-to-record mapping
   have not been recovered. Capture and analysis artifacts are under
   `extract/analysis/native_motion_pose_s47_dense1800_v2/`.

   Comparing those seven post-transform points with the 18 attachment-row
   translations gives a repeatable partial correspondence. Across the 89
   checkpoints, point 0 coincides with row 0 (also duplicated at rows 10/11);
   points 3, 4, 5, and 6 have nearest rows 5, 9, 14, and 17 for both fighters.
   Over the 60 same-motion consecutive pairs, root-relative point and row
   movement fits at scale 0.99–1.04 with normalized residuals 0.06–0.17 for
   those four pairs. Points 5/6 therefore track the two wrap rows, and points
   3/4 track the two empty selector rows that still carry transforms. Point 1
   stays near row 1, while point 2 has no stable direct row assignment. The
   row-0 X axis also follows the point-0-to-point-1 torso direction (mean
   absolute dot 1.000 for Jacky and Akira). This narrows the anchor hierarchy,
   but does not identify the other attachment rows or the 42-field rotation
   assignments; the inferred renderer rig remains visibly wrong.

   A parent-relative rotation fit then recovered four exact dynamic links.
   For each candidate, `R_parent^T * R_row` changes by the same Z-Y-X Euler
   delta as the assigned packed group: row 2 under row 0 uses group 3; row 5
   under row 4 uses group 5; row 6 under row 0 uses group 6; and row 9 under
   row 8 uses group 8. Jacky contributes 12–29 dynamic pairs over 3–7 motion
   tracks per link; Akira independently reproduces the same links with zero
   measured orientation error (2–28 pairs, 2–12 tracks). These mappings are
   now in `src/native/motion_pose.c`, including rows 5 and 9: their selector
   entries have no mesh, but their matrices are real pivots. The rest offsets
   and remaining row/group links are still inferred, so the update does not
   make the current preview a verified pose.

    `tools/native_attachment_parent_fit.py` now tests every attachment row
    against every possible parent and packed pose group, fitting a constant
    bind rotation over changing-phase pairs within each motion track. On the
    1,799-frame state-47 timeline it independently recovers rows 2/0 group 3,
    5/4 group 5, 6/0 group 6, and 9/8 group 8 with zero measured bind drift.
    It also finds root-relative candidates for rows 14/group 11 and 17/group
    13: median drift is below 0.00001 degrees across four/five tracks, but the
    worst track reaches 2.29/9.24 degrees. Those two wrap assignments are now
    wired as provisional links; the lower consistency means they need another
    independent capture before treating them as recovered. Full report:
    `extract/analysis/native_attachment_parent_fit_v2.json`. Reproduce it with:

    ```powershell
    python tools/native_attachment_parent_fit.py `
      extract/analysis/native_motion_pose_s47_dense1800_v2/pose_vectors_timeline.jsonl `
      --top 60 --out extract/analysis/native_attachment_parent_fit_v2.json
    ```

    The same analyzer now ranks parent candidates by how stable the captured
    parent-local translation stays across each track. That ranking does not
    identify a unique hierarchy for the remaining rows, so I have not used it
    to wire more guessed parents. It does confirm the specific pivot offsets
    already visible in the exact row-relative samples: rows 5/9 are +0.25 on
    their parent's local X axis for Akira; Jacky's median is +0.27 (0.015
    standard deviation). Those measured offsets replace the old zero-position
    pivots in `src/native/motion_pose.c`. The rendered preview is unchanged
    because rows 5/9 have no directly attached mesh; their matrices remain
    needed for the recovered selector pipeline. The extended rotation and
    translation report is `extract/analysis/native_attachment_parent_fit_v3.json`;
    regenerate it with the same command above, changing the output name to v3.

    The retail call body at `0x8C09EAF2` explains why row fitting alone cannot
    supply the full rig. It selects the 108-byte kind row, calls
    `0x8C09DA72` to transform the seven motion anchor points, then calls
    `aim_frame` for output blocks at actor `+0x200` and `+0x300`, and
    `aim_frame_b` at `+0x480` (with a conditional second block at `+0x540`).
    The builder also composes additional actor angles and copies its generated
    matrices into the selector table. The point transform is available in
    `src/native/motion_vectors.c`; the complete source-level orchestration and
    its slot copies still need to be ported. Use
    `python tools/sh4dump.py f 8c09eaf2 420` to inspect the retail body.

    The actor-input capture and point-transform checks are reusable tools:
    `native_pose_timeline_extract.py` records yaw, actor flags, pose flags,
    and position; `native_motion_points_audit.py` compares the seven-point
    calculation with the captured output. `native_motion_root_orientation_audit.py`
    checks whether captured anchor-pair directions explain each matrix axis.
    For a focused kind-0/7 comparison of axes 1 and 2, run:

    ```powershell
    python tools/native_motion_root_orientation_audit.py `
      extract/analysis/native_motion_pose_s47_dense1800_v2/pose_vectors_with_actor_inputs_v3.jsonl `
      --kind 0 --kind 7 --row-axis 1 --row-axis 2 --top 20
    ```

    The anchor direction is an incomplete explanation so far: row-0 axis 0
    matches point 0-to-1 exactly in both kinds, while the best remaining
    directions are weaker (Jacky row-0 axis 2 aligns with point 3-to-4 at
    median absolute dot 0.956). The direct `0x8C09D9EA` angle sequence does
    not match the final captured row-0 matrix and has not been wired in.

    I re-extracted actor inputs from the state-29 timeline, which actually
    contains the native preview clips `0x2A9` and `0x953`; the earlier state-47
    fit uses different motions and cannot justify changing those clips. The
    reusable root audit now ranks directed anchor-pair bases and tests a
    constant bind correction per actor kind and motion. For motion `0x2A9`,
    kind 1's best basis is X=point 0→1, Z=point 3→2 (17 samples, 2.00° raw
    median, 0.44° bind-corrected p95). For `0x953`, kind 8's best is X=0→1,
    Z=3→4 (12 samples, 1.76° raw median and 0° bind-corrected p95). The
    corresponding kind-3 segment has only four samples and does not share a
    stable bind correction. This is a stronger root-orientation candidate,
    but still needs another capture and the live `+0x61` mode mapping before
    it can replace the guessed rig. The matching state-29 point audit contains
    seven samples and reproduces the seven-point outputs to rounding except
    for two 0.0306-unit outliers. Reproduce the inputs and reports with:

    ```powershell
    python tools/native_pose_timeline_extract.py `
      --timeline extract/analysis/native_motion_pose_s29_dense1800_v1/motion_timeline.csv `
      --image extract/exe/1ST_READ.unsc.bin `
      --out extract/analysis/native_motion_pose_s29_dense1800_v2/pose_vectors_with_actor_inputs.jsonl
    python tools/native_motion_points_audit.py `
      extract/analysis/native_motion_pose_s29_dense1800_v2/pose_vectors_with_actor_inputs.jsonl `
      --motion-id 0x2a9 --motion-id 0x953 `
      --out extract/analysis/native_motion_points_audit_s29_2a9_953.json
    python tools/native_motion_root_orientation_audit.py `
      extract/analysis/native_motion_pose_s29_dense1800_v2/pose_vectors_with_actor_inputs.jsonl `
      --motion-id 0x2a9 --motion-id 0x953 --min-samples 1 `
      --out extract/analysis/native_motion_root_orientation_audit_s29_2a9_953.json
    ```

   The current preview confirms that the remaining defect is the inferred rig,
   not just the choice of animation phase: Jacky's `--zero-fields` bind image
   is already visibly disconnected, and the captured 0x953 pose changes only
   a few fields in the first nine frames. `tools/native_motion_preview.c` now
   labels these images as diagnostic output. The standalone match uses the
   authored stance and action poses described below.

   The seven-point transform and the pose fold now have C regression tests.
   `vf3nativemotionvectors` (tests/native_motion_vectors_replay.c) checks the
   yaw rotation, the four mode Y drops (6/8/11/12, pool floats at
   0x0C09DBF0..FC) and their gate on actor +0x48 & 0x29000, the 0x20000000
   origin subtraction, the Y-suppression helper below, and argument
   validation, against values computed from the disassembly in the test.
   `vf3nativemotionpose` (tests/native_motion_pose_replay.c) checks that
   every matrix is finite at bind for both rigs, that each measured or
   provisional row/group link (2/3, 5/5, 6/6, 9/8, 14/11, 17/13) moves when
   its own group turns and that row 1, which is outside all six subtrees,
   does not. It deliberately does not assert the authored bind joints.

   The root row is no longer authored. `vf3_native_motion_row0()` /
   `vf3_native_motion_pose_actor()` in `src/native/motion_pose.c` rebuild
   row 0 from the recovered orchestration chain: root orientation from pose
   fields 0..2 and the actor yaw, the seven-pass point 0 as the translation,
   the halfword frame from fields 3..5 and the actor `+0x22E4` argument, and
   the unit-triple heading/pitch from the summed actor triple (point 1 plus
   the `+0x208C` floats). `vf3nativemotionrow0`
   (tests/native_motion_row0_replay.c) proves it against an independent
   re-statement of the chain and against the four retained `0x8C09EAF2`
   specimens (all match to 2e-4; 13/13 mutations caught). The runtime host
   still does not carry the actor inputs the chain reads, so `vf3port` keeps
   the authored bind row until the native fight state supplies them;
   `vf3nativemotionpreview --row0 ...` exercises the recovered chain with
   the inputs supplied explicitly. See `docs/re/motion_row0.md`.

   The Y-suppression condition in the audit was inverted for one test.
   At 0x0C09DB7E the guest uses a plain `bf` against actor & 0x8000: `bf`
   branches when T is clear, and `tst` leaves T clear exactly when the bit
   is set, so the suppression runs only when that bit is CLEAR. The other
   three tests are `bt`/`bt/s` and require their bits set (global 0x800,
   actor 0x40000, pose 0x21000). `tools/native_motion_points_audit.py` and
   the new `vf3_native_motion_zero_y_mask()` helper in
   src/native/motion_vectors.c now encode it that way. No retained timeline
   exercises the arm (the global bit is clear in every sample), so this
   rests on the disassembly, not a capture.

   Re-running the audit after that fix changes nothing in the captures, and
   the remaining mismatches are checkpoint-ordering artifacts, not transform
   errors: on the state-47 timeline 132 of 178 rows reproduce the captured
   outputs to under 1e-4 (median row-max error 8.6e-7 for both actors),
   and the other rows' outputs lag their inputs by a sampling step - e.g.
   frame 760's outputs equal frame 740's actor position plus the new
   channel, exactly as a checkpoint taken between the orchestration and the
   next motion evaluation would produce. The state-29 kind-8 segment
   (frames 1260-1590) is one frozen checkpoint repeated twelve times.
   The earlier note that the state-29 audit reproduced "except for two
   0.0306-unit outliers" understated this; the median and the exact rows
   are the evidence for the transform.

   `native_pose_timeline_extract.py` now includes the 23 variable-stride joint
   records in those timelines, and `native_pose_channel_correlate.py --table
   joints` compares their rotation matrices to packed pose groups. Across 56
   samples in each of states 47 and 48, all 23 joint rows changed. The best
   one-group candidate in both captures was packed group 11 against row 17 at
   actor `+0x500`; its local-orientation RMS was 14.479/15.186 degrees and its
   angle-magnitude RMS was 12.259/9.137 degrees. Group 13 against row 22 at
   `+0x5C0` was similarly weak. These fits do not support wiring a direct
   packed-group-to-joint transform; parent composition and the joint-update
   helper path remain unresolved. Reports are retained as
   `joint_rotation_fit_20261107.json` beside each pose timeline.

   A longer neutral replay from state 29 sampled both actors every 30 frames
   for 1,799 frames. The timeline contains 41 and 42 compatible same-motion
   matrix pairs, with 20 and 22 dynamic-phase pairs. Running
   `native_pose_channel_correlate.py` on this larger sample invalidated the
   short-window attachment candidate: the best direct rotation fits remain
   about 12 degrees RMS, while the leading bone fits exceed 47 degrees. The
   seven leading translation groups also do not fit a single matrix row
   consistently. This rejects direct channel-to-row application as a usable
   pose port; it does not rule out a mapping through the joint hierarchy or
   intermediate actor records. The raw samples and report are retained under
   `extract/analysis/native_motion_pose_s29_dense1800_v1/`.

   ```powershell
   python tools/native_motion_timeline_probe.py `
     --state tools/emu/flycast-build/data/vf3_29.state `
     --frames 1800 --image extract/exe/1ST_READ.unsc.bin `
     --actor 0x0c1fefe4 --actor 0x0c20138c --checkpoint 30 `
     --include-pose --out extract/analysis/native_motion_pose_s29_dense1800_v1
   python tools/native_pose_channel_correlate.py `
     extract/analysis/native_motion_pose_s29_dense1800_v1/pose_timeline.jsonl `
     --table both --feature both --minimum-dynamic-pairs 3 `
     --max-gap 30 --output extract/analysis/native_motion_pose_s29_dense1800_v1/channel_correlation.json
   ```

   `tools/front_to_fight_capture.py` provides a reusable cold-boot menu probe.
   Its first version mislabeled the Flycast/KOS button bits: `0x10` is D-pad
   Up and `0x1` is C (which the standard-pad model masks off), not Start/A.
   The tool now defaults to Start `0x8` and A `0x4`. The earlier 5,400-frame
   run on 2026-11-06 used the wrong bits and produced states 1–8. State 7 (frame 4,200)
   carries actor kinds `+0x60 = 1/21`, `+0x61 = 1/8`, motions `0x2A9/0x953`,
   cycles `160/64`, and usable basis vectors in all 23 matrices for both
   actors. State 8 (frame 4,800) has motions `0x7DF/0x162` and cycles `42/63`.
   These records provide more natural pose snapshots, but do not identify the
   fighters or actions. Replaying state 7 for 180 frames produced 1,116,783
   instructions in the BIOS address range and no fight-loop PCs. Its populated
   actor records and matrices are stale data, so it is not a fight or
   player-control seed.
   Capture data is retained under the ignored
   `extract/analysis/front_to_fight_probe_20261106_v1/` directory. Reproduce
   the corrected cold-boot probe with:

   ```powershell
   python tools/front_to_fight_capture.py `
     --out extract/analysis/front_to_fight_probe_20261106_v3 `
     --frames 5400 --start-frame 900 --tap-interval 150 `
     --tap-length 15 --tap-until 2400 --start-mask 0x8 `
     --confirm-mask 0x4 --checkpoint 300
   ```

   `front_to_fight_capture.py` supports `--tap-until` to stop scripted taps
   before a long neutral soak. The earlier 54,000-frame run saved 14
   checkpoints with the old Up/C defaults; checkpoint 3 (frame 10,800)
   contains an autonomous Akira/Jacky pose with kind bytes `0/0` and `20/7`,
   motion IDs `0x760/0x5A9`, and usable 23-row matrix tables for both. A
   180-frame pulse replay kept both motion IDs unchanged while their phase
   fields advanced. The fight workers ran, but action-update PC `0x0C0AD1B8`
   did not. The old replay's `0x10` pulse was D-pad Up, so it provides no
   evidence about Start. Re-run with the corrected masks before drawing
   conclusions about player control; details are in
   `docs/re/front_to_fight.md`.

   The corrected 5,400-frame capture uses Start `0x8` and A `0x4` and saves
   17 states at 300-frame intervals. `tools/front_to_fight_state_scan.py`
   replays each for 90 frames with instruction tracing in both RAM mirrors.
   Nine checkpoints run
   fight workers and the MT evaluator, but none reaches controller merge
   `0x0C09AF6C`, selected-port reader `0x0C09B006`, or action update
   `0x0C0AD1B8`; the active states still look like attract choreography.
   The capture and per-state trace summary are under the ignored
   `extract/analysis/front_to_fight_probe_20261106_v3/` and
   `extract/analysis/front_to_fight_state_scan_corrected_v3_aliases/`
   directories.
   A follow-up scan replayed all 19 checkpoints from the 2026-11-07 frontend
   ladder with Start/A pulses. Eleven entered fight-worker code; none reached
   controller merge, selected-port read, or action update in either RAM
   mirror. The captured actors therefore still do not provide player-control
   evidence. The report and command are in `docs/re/front_to_fight.md`.
   The capture tool now accepts existing KEYF timelines, and the repo's
   `vf3_play_boot_mix.txt` plus a Start-held-through-frame-900 schedule were
   scanned the same way. Neither reached the controller readers. One
   action-update hit at the latter's checkpoint 16 also occurred under
   neutral, Start-only, and A-only input, so it is not evidence of a controlled
   action. A full cold-boot interpreter trace recorded one selected-port read
   at `0x8C09B006` but no controller merge or action update; its code path
   differs from the recompiler-saved checkpoint replays. The BIOS P2 alias
   `0xA0000000` is now accepted by `tools/trace_bin_sum.py`, which lets it
   summarize cold-boot traces. Details and reproduction commands are in
   `docs/re/front_to_fight.md`.

   `tools/native_input_trace_compare.py` now compares selected PC counts
   across retained input and neutral traces using the same streaming trace
   reader. The state-3 pulse and neutral replays have equal counts at the
   sampled `0x0C09D*E2` sites and `0x0C09D6E0`, and both have zero hits at the
   cited input spooler `0x0C0B1AC0` and motion update `0x0C0AD1B8`. Their total
   instruction counts differ slightly, so this only narrows those traces as
   evidence; PC counts do not establish equal machine state:

   ```powershell
   python tools/native_input_trace_compare.py `
     extract/analysis/fight_pc_trace_long_s3_v1/instruction_trace.bin `
     --candidate neutral=extract/analysis/fight_pc_trace_long_s3_neutral_v1/instruction_trace.bin `
     --pc 0x0c0b1ac0 --pc 0x0c09d4e2 --pc 0x0c09d6e2 `
     --pc 0x0c09dbe2 --pc 0x0c09dce2 --pc 0x0c09dee2 `
     --pc 0x0c0ad1b8
   ```

   The retained state 26 is the correct Akira/Jacky matchup (fighter kinds
   `0` and `7`, actor addresses `0x0C1FEFE4` and `0x0C20138C`). Its current
   motion fields are `0x41A`/cycle 60 and `0x5C8`/cycle 48; each mounted stream
   matches 13 of 91 extracted MT packs. `tools/pose_state_inventory.py` scans
   retained states for actor metadata and matrix quality. In state 26 both
   matrix spans are zero despite nonzero variable-stride joint records. A
   controlled probe at the reached GD exec-server wait loop `0x0C0434D0`
   captured five complete builder calls across those actors (one probe was
   rejected); all 23 output rows changed, but each basis remained zero, so
   those synthetic matrices are translation-only.

   State 27 supplies a natural, usable pose for the Jacky actor at
   `0x0C20138C` (`+0x60 = 20`, `+0x61 = 7`, motion `0x5C8`, cycle 48); all 23
   rows have nonzero basis vectors. Its other actor is kind 4 rather than the
   target Akira kind 0, so this is not a complete target-pair pose. Applying
   the old sequential hypothesis, Jacky slots 17–39 to matrix rows 0–22, still
   scatters the small parts around the fighter. The earlier s29 preview used
   matrices from a different actor (`+0x60 = 11`, `+0x61 = 3`) and was a
   mismatched fixture; that result is superseded by the state-27 comparison.
   The matrices establish a usable Jacky pose, but the slot-to-bone mapping and
   the Akira pose mapping remain open. `tools/pose_matrix_inspect.py` reports
   translations relative to row 0 and basis lengths; the reports remain
   diagnostic and do not assign POL slots or MT channels. Although the Jacky
   actors in states 26 and 27 share motion `0x5C8` and cycle 48, their 23 joint
   records differ in 269 of 368 words; those fields alone do not determine the
   sampled pose.

   The reusable inventory was then run across all six retained fight states
   (26, 27, 28, 29, 45, 46) for both actor addresses. State 26 remains the only
   state with the target kind-byte pair `0`/`7`, and both matrix tables are
   zero there. State 27 has a usable kind-7 Jacky pose, but its other actor is
   kind `4`; the usable kind-0 Akira pose is absent from all six states. States
   28/45 and 29/46 have usable matrices but different kind-byte pairs. A
   120-frame memory-watch run from state 26 stayed at the GD wait PC
   `0x0C0434D0` and recorded no writes to either matrix table, so that state
   does not naturally advance into a rendered fight pose.

   `tools/pose_slot_matrix_report.py` now emits the transformed AABB for every
   slot/matrix pair as review data. The state-27 Jacky report has 598 candidates
   across slots 17–42 and rows 0–22. It supplies no semantic mapping; pose
   playback remains blocked on that evidence.

   `tools/native_pose_audit.py` now packages the state inventory, raw matrix and
   joint exports, and slot/matrix candidate reports into one reproducible
   bundle. The six-state target-pair run produced 12 actor/state rows. With
   filters `0x0c1fefe4:0=MKAO_AKI.POL` and
   `0x0c20138c:7=MKAO_JAC.POL`, it emitted one candidate report: the state-27
   Jacky pose (713 rows across all 31 tagged slots). State 26's target Akira
   and Jacky matrices are both degenerate; the other nine model/state pairs
   have different kind bytes. Within that six-state set, no capture contains
   usable poses for both target fighters. States 47 and 48 below later supply
   a target-pair pose, while the mesh source and transform work remains open.

   An isolated Flycast run resumed state 26 with the restored disc and saved
   frames 300 and 600 as states 47 and 48. Both states contain the target kind
   pair and 23/23 usable bone matrices for each actor. In both captures,
   Akira selector entry 1 (`0x242`) emits seven display-list nodes whose
   positions and non-position vertex attributes match MKAO_AKI slot 3 meshes
   0–6 exactly. Some of those meshes also occur through slot 21 aliases. This
   identifies the source meshes for this selector entry only. Jacky selector
   entry 1 (`0xe06`) emits five nodes; none has an exact tagged-mesh position
   or attribute match. The nearest candidates vary between slots 3 and 14.
   In state 47, an ordered affine fit also has no strong Jacky candidate; its
   only equal-count mesh match has a mesh-radius-normalized RMS residual of
   `0.935`.
   The later two-mesh search finds recurring shape candidates in states 47 and
   48, including an exact point-count pair for node 0, but its ordered affine
   fit has mesh-normalized RMS `0.646`. Trying pairs of the captured 18
   attachment rows gives normalized nearest-point RMS `0.38`–`0.57` for nodes
   0–3 and `1.12` for node 4; the winning row pairs vary by node. These
   rankings remain diagnostic and do not justify a renderer mapping.
   In state 47, applying either the 18-row attachment table at actor `+0x180`
   or the 23-row bone table at `+0x7c0` produces no exact vertex match. The
   sphere rankings do not support a bone assignment, so the native renderer
   remains unwired to these matrices. Reproduction and detailed tool output are in
   `docs/re/evidence_tools.md` and
   `extract/analysis/native_pose_audit_s26_after_disc_v1/pose_audit.json`.

   Static tracing of the shared motion setter `0x8C0AD178` found five direct
   branch callers and 32 PC-relative literal loads of its address. Several
   handlers call it indirectly after selecting a halfword from actor-specific
   state tables. In `f_8c0aa208`, for example, the selected value is compared
   with actor `+0x3C` and only published when it changes. This confirms that
   the setter is part of state-driven motion transitions; it does not expose a
   direct button-to-motion mapping. The address lookup is reusable through
   `tools/sh4_function_at.py`, alongside `tools/sh4_literal_scan.py` and
   `tools/sh4dump.py`:

   ```powershell
   python tools/sh4_literal_scan.py extract/exe/1ST_READ.unsc.bin `
     --base 0x8c010000 --target 0x0c0ad178 --width 4
   python tools/sh4_function_at.py extract/analysis/funcs_1ST_READ.unsc.bin.csv `
     --address 0x8c0aa2b4 --address 0x8c0aa37c --physical-aliases
   python tools/sh4dump.py 8c0aa208 436
   ```

5. **Fight behavior (blockout only):** replace placeholder combat values with
   readable C mirroring recovered VF3 per-frame state, movement, attack phases,
   hitboxes, guard, damage, stun, knockdown, recovery, timer, rounds and KO.
   Add a basic CPU opponent that selects legal actions from the native fight
   state. Derive
   behavior from the existing offline captures, notes and original game data;
   keep runtime rules in `src/native` rather than routing through generated
   guest adapters. Gate: deterministic C cases cover movement, hit/guard,
   round transitions, timeout, KO and rematch.

   The SDL preview uses a shared punch/kick/throw table for active frames,
   damage, capsule geometry and knockback. The CPU checks that same capsule
   geometry when choosing an attack. Both attacks on a tick are evaluated
   before applying damage. Unblocked knockback can cause a ring-out, and
   tied results replay the round. These rules use preview tuning. The match
   still needs verified move values, action-specific throws and pose-derived
   collision geometry for the playable port.

6. **Native presentation and sound (preview):** a smoothed camera tracks both
   fighters and projects their roots and ST01 scenery in the same view. Slot
   zero supplies the floor height for each fighter and its contact shadow.
   The host draws the arena over the surrounding scenery and depth tests the
   characters per pixel. The live preview uses authored stances and actions
   while offline tools retain the diagnostic MT-to-attachment path. `ST01_E` contains
   local meshes whose runtime placement and selection still need recovery.
   The SDL mixer combines a looping music track, distinct hit and guard
   effects, round cues, and fighter voices. The two contact events survive a
   same-tick trade. Music ducks at round end and returns to fight level on the
   next round when a fight track is supplied. The preview synthesizes effects.
   Candidate sample 1 from each VO package plays at attack start. A VFA pack
   can override each cue with a WAV using `tools/pack_assets.py --audio-dir`.
   Retail DTPK sequence playback, sound-ID mapping, and stage effect placement
   remain open. `vf3nativeviewtest` checks floor and projection behavior.
   `vf3nativeaudiotest` checks cue routing, simultaneous playback, stereo
   output, looping, ducking, and rematch. Use SDL's dummy drivers with
   `vf3port --frames 120 --capture build/fight.png` for a bounded host check.

   **Fighter and terrain units.** The retail ordinary fighter path at
   `0x8C0A7662` and scene-node path at `0x8C0A76EC` pre-multiply the
   active transform with the same scene matrix at `0x0C2A5F60`. In
   Flycast states 47 and 48, the scene matrix and all 18 attachment matrices
   of both fighters have basis lengths within `6.2e-7` of 1. Those states
   are on ST0C. The ST01 floor in the shipped POL spans 16.6764 by 17.1833
   world units. Sampling the ST01 CLI height grid with the lookup from
   `0x8C068E0E` gives a median height difference of 0.124 units for the 108
   floor vertices inside `|x|, |z| <= 4`.

   A clean Flycast run reaches active ST01 at frame 7800 under
   `extract/analysis/st01_oracle_view_v1/data/vf3_26.state`. The stage
   byte at `0x0C29B880` is 1 and the captured floor vertex records match
   `ST01.POL`. The two actor positions start near `(-1, ground, 0)`
   and `(1, ground, 0)`. At frame 8400 (slot 28), factor the combined
   matrix at `0x0C19D4D8` into the scene basis at `0x0C2A5F60` and the
   horizontal and vertical projection gains. The camera-space depth of
   the fighters' midpoint is 6.14119 and they are 1.83117 units apart
   horizontally. The viewport gains for a centered 720x540 mapping of the
   original 640x480 viewport are 831.0015 and 805.0326 pixels.

   The SDL host adds the floor placement to the fighter pose in shared
   world units and projects both through those measured parameters.
   `vf3nativeviewtest` compares two actor positions and three ST01 floor
   vertices with the combined matrix to 0.002 pixel. The captured bout
   has fighter kinds 4 and 7.

   **Camera update.** At `0x8C06D138` the retail draw driver dispatches
   through the table at `0x0C0F25B8` using the camera record's mode
   byte at `+0x450`. The captured fight uses mode 3, whose entry
   `0x8C090FBC` resolves the fighter records and runs the target
   selection stages before calling `0x8C08F11C`.

   `src/native/fight_camera.c` ports the position, target and lens
   updates from `0x8C08F11C` and produces the view from the yaw, pitch
   and translation at `0x8C06D16A`. The eye and target use separate
   distance-dependent gains. The lens uses the retail atan table and
   switches from fixed-point easing to the selected value when its
   countdown expires. Three ST01 entry/exit pairs agree within
   `2e-6` on eye and target and exactly on the lens and angle words.
   The SDL uses this filter and shares the resulting view matrix
   between stage and fighters. Its ST01 fight now uses the recovered
   mode-3 framing instead of a fixed-angle midpoint and distance
   proportional to fighter separation. The old drawing multiplier appears
   only in the conversion to the existing preview contact ranges.

   The adjustment at `0x8C0906B6` selects a profile with
   `(stage_style_byte + bank) >> 1`. The stage's four style bytes are
   read at `0x0C115F10`; the three condition-dependent bank values are
   0, 8 and 16. The halfword at `0x0C115EF8 + 2 * profile` is a backward
   offset to a terminated list of `(record_offset, float)` pairs.
   The routine blends each current field toward its table value using
   the weight at camera record `+0x1e0`. The native selector uses the
   generated table in `src/native/camera_profiles.inc`. The same file
   contains the per-stage boundary geometry selected at `0x8C06DEA4`
   from the backward offsets at `0x0C119B78`. The ST01 and ST0C
   boundary records agree with the Flycast states. The differential test
   `vf3nativestateresolve` runs all 192 stage, bank and style combinations
   against the translated retail body and compares the resulting nine
   profile fields. The SDL runs the profile adjustment after framing and
   before updating the eye and target channels, as mode 3 does.

   The anchor and framing channels both call `0x8C08E910`. The raw eye
   and target from `0x8C08FFD0` are at `+0x10c` and `+0x154`. The
   two calls at `0x8C08EBE8` read those values and update position and
   velocity at `+0x118/+0x124` and `+0x160/+0x16c`. The final filter
   reads the updated positions. The readable motion step matches four
   channels from `0x8C08EBD0` and `0x8C08EBE8` on ST01 within
   `2e-6`, including the speed limit and damping. The normal ST01
   framing leg carries the arena boundary at `0x0C119708`, biases the
   target near an edge, adjusts distance to fit the actors, probes the
   terrain, and computes the eye and target heights. The orbit radians
   from `0x8C08F8BE` match all three retained inputs exactly. The
   six framing coordinates match within `2.5e-5` in those captures.
   State 33 exercises both a nonzero edge bias and a framing distance
   above its minimum.

   Normal framing reads four floats per arena from `0x0C116128`: the
   terrain floor, distance cap for the height term, vertical framing
   cap, and maximum drop from eye to target. Their consumers are
   `0x8C09026A–0x8C090668` and the ground sampler at `0x8C08FE52`.
   `tools/flycast_camera_state.py --profile-header` emits all 16 rows.
   The eye probe also uses the stage slopes at `0x8C06E1A8`. The replay
   test holds the framing inputs fixed and checks target heights 6.6
   on ST01 and 9.7 on ST0C when the floor probe returns 5.0.

   The SDL clock includes time already spent drawing and presenting
   before calculating the wait to the next 60 Hz tick. For a reusable
   capture of the camera and its presentation cadence run
   `python tools/native_stage_smoke.py --frames 180 --camera-traces extract/analysis/native_camera ST01 ST0C`.
   To measure on the window renderer, run the Release build with
   `--stage ST01 --frames 240 --camera-trace extract/analysis/vf3_camera_st01_window.csv`
   and read it with `tools/native_stage_smoke.py --summarize-camera`.
   On Windows this recorded 241 presentations over 240 simulation
   ticks, with zero skipped ticks and a 16.62 ms median frame interval.

   At `0x8C08E68C` the resolved pair can supply actor position
   (`+0x10`), attachment row 1 (`+0x1f0`), or attachment row 10
   (`+0x430`). The trace on ST01 dense state 20 shows the matrix copy at
   `0x8C03B56A` writing row 10 and the actor translation at `0x8C07488C`
   adding to it. The camera selection applies the actor flags and traits,
   flips Z, and applies the angular correction when the actor state asks
   for it. `vf3nativestateresolve` checks that vector calculation against
   the translated routine in all 20 resolver scenarios. The standalone
   pose provides both unfitted attachment vectors. The standalone fight
   still supplies its ordinary actor state, so it continues to select row 1.

   The mode 7 cinematic update enters at `0x8C0C8BE4`. Its follow step
   at `0x8C0C8758` eases the eye and target together, applies an integer
   lens change, and derives the view angles. `vf3nativeviewtest` compares
   this step against ST01 Flycast samples in phases 1 and 3. Both samples
   match the lens and angles exactly and the six coordinates within
   `2e-6`. The standalone game still starts directly in combat. The
   mode-7 director now derives its destinations from the ordered actor
   pair in `0x8C0C86DA` and handles phase advancement and the exit to
   mode 2 in `0x8C0C8BE4`. The test feeds actor records and the motion eye
   from states 26 and 27 and checks the post-update camera and mode. Phases
   1 and 3 have live comparisons. The native director ports actor ordering
   (`0x8C0C8C5C`) and activation (`0x8C0C8CA4`). It selects mode 7 from the
   scripted-camera flag and wait byte, or mode 23 from the round flags,
   result, presentation and actor side. The mode-23 update at `0x8C0C8640`
   advances on the corresponding side flag in scene 7 and shares the mode-7
   goal calculation. The guest-based SDL host's router now serves the mode-23
   entry. Its previous translation started at `0x8C0C8644`, two instructions
   into the body. The twelve other unclaimed entries from the retail table
   at `0x8C0F25B8` are also served. The image check compared all 540 emitted
   statements and the dispatch audit resolved all 29 slots. The director
   matched the translated bodies in 256 ordering and activation cases. The
   mode-23 differential matched six update cases, including the return to
   mode 2, which starts a 64-tick lens transition. The standalone match
   still needs the retail scene state.

   **Live anchors.** The ST01 dense state 33 trace caught `0x8C0AF7D4`
   copying the active motion flags to actor `+0x48`. The ring-point probe
   (`0x8C0CA788`) and boundary classifier (`0x8C0CAC0E`) write the contact
   word at `+0x18c4`, which is ring point 26 in the actor's flag table.
   The two words at the selector were `0x10004` and `0x8004`. Their shared
   bit 2 enabled the alternate anchor path with camera flags zero. The
   first actor's `0xA4000000` selected attachment 10 and the second actor's
   `0x8C020000` selected attachment 1. The native selector reproduced both
   output vectors bit for bit. The standalone match still needs motion
   state and ring-point transforms from the fight engine for live selection.

   **ST01 ground height.** The pointer at `0x0C1B9610` in state 28
   leads to the same 65,536 bytes as the height grid at the offset
   stored in `ST01.CLI+4` (`0x213e0`). The grid has 128 rows of
   128 floats. The ordinary path at `0x8C068E0E` clamps both axes
   to ±12, maps each to `64 + 5 * coordinate`, and interpolates the
   four neighboring heights. The SDL reads this grid directly from
   its asset archive for fighter placement and the tracking inputs.
   The comparison tool matched all 71 lookup results in the retained
   ST01 trace within `1.3e-6`. The other stage-specific coordinate
   transformations do not apply to ST01.

   **ST0C in SDL.** `vf3port --stage ST0C` loads the arena and environment
   POL/TEX pairs and uses the ST0C camera profile and heights from ST0C.CLI.
   The loader at `0x8C068C36` replaces two cells in the CLI buffer. Applying
   the same two stores yields all 16,384 words in Flycast state 12, and the
   height lookup matches 62 traced calls within `2.04e-6`. The horizontal
   projection uses the cotangent of the half lens angle from `0x8C03D4F0`.
   A seeded test projects two fighter roots from state 12 within 0.002
   pixels in the SDL viewport.

   ST0C now uses a common depth buffer for the arena, scenery, and fighters.
   At opening field 87 the old SDL submission order let cliff and wall faces
   cover the stair treads and parapets. With the same camera and POL data,
   depth testing exposes those surfaces. The wide shot at field 86 also
   shows the foreground platform and the rear parapet visible in Flycast
   landmark TA 175. The `vf3nativeviewtest` occlusion check submits the same
   two overlapping triangles in both orders and requires the near color
   and a depth of 2.0 at the center pixel.

   ST0C's sky uses the full `CP_SKY09.BIN` texture matched at VRAM
   `0x264000` and the sprite scroll from `0x8C0C4F80`. The test checks
   the four sprite rectangles for the same state. SDL repeats the sky into
   the additional left margin of its wider viewport. The fight shell still
   uses the preview's ring-out rules and normal combat camera.

   ST01 loads the two VQ pages in `CP_SKY1D.BIN`. Both pages match the
   VRAM bytes starting at `0x70CC80` in frame 35 of the ST01 Flycast
   capture. The stage state selects atlas entry `0x423E` with sky yaw
   and pitch biases of −31232 and 16. The atlas entries `0x423E–0x4243`
   supply the three panorama bands, the final band on the second page,
   and the vertical fill strips. `0x8C0C5048` lays those out in camera
   scroll coordinates. The native replay checks the three sky packets
   from frame 35 using their integer scroll bins `(1468, -29)`.
   The shapes and UV endpoints match. The fight state itself differs in
   the standalone capture, which uses Akira and Wolf.

   ```text
   python tools/flycast_camera_state.py --sky-tiles 0x423e 6 extract/exe/1ST_READ.unsc.bin
   python tools/pvr_asset_match.py extract/analysis/st01_hud_reference/reference_pvr.bin --raw extract/gamedata/CP_SKY1D.BIN
   build/vf3ta.exe extract/analysis/st01_hud_reference/ta_fr35.bin 8 0x70cc80
   ```

   **Additional arenas.** ST02, ST04–ST09 and ST0D–ST0F load their own
   floor and environment POL/TEX pairs, CLI height grid and camera boundary.
   ST02 and ST07 scale X and Z, and ST0D folds both axes before the common
   height lookup, per `0x8C068D54`. `vf3nativeterrainwrap` compares the SDL
   coordinate transform with the readable retail routine using the literal
   words at `0x8C068E50` and `0x8C068E54`. The cases include points near a
   fold boundary. `python tools/native_stage_smoke.py` exercises the load
   and fight tick path for all thirteen selectable arenas. The presentation
   evidence and remaining stage effects are recorded below.
   `vf3port --stage ST0B` loads the environment package and base CLI grid
   for a playable preview. The eight regions start at the positions and
   dimensions copied by the retail constructor. An adjacent `.st0b-platforms`
   sidecar can supply captured transforms to the platform renderer and terrain
   lookup. The preview camera follows the sampled floor elevation. The
   available Flycast state inventory returned no visible ST0B camera record.
   `CP_ST0B.BIN` is the stage selection graphic (`CPIC_SEL_ST0B.BIN` in the
   build manifest). The original object table names six objects for ST0B.
   Object 12 owns the eight moving platforms. Its constructor copies the
   records at `0x0C0F5F88` into the same `0xb0`-byte region records that
   the terrain code reads. Models `0xF20` through `0xF27` are submitted
   by `0x8C08814C` with each region's current matrix. The dispatcher audit
   resolves all 30 object callbacks. Two directed constructor cases replay
   exactly, and a separate check compares all eight initial matrices,
   origins, dimensions and model IDs with the image. The retail tick has
   now been exercised in two directed Flycast calls seeded with that
   constructor output and the two actors from state 47 (ST0C). The stage
   object points at the captured platform data and the fixture clears the
   tick's inhibit bits. Both calls update both matrices of all eight regions.
   The phase moves `0 -> -10` and `100 -> 90`, and the Y translation of
   model `0xF20` moves from `2.8599999` to `2.8658798` and `2.8637605`
   respectively. The full register and RAM replay passes `2/2` at the
   callback address `0x0C087E04` from the original dispatcher table.
   The observer's bare `entry` line redirects into the cached mirror, where
   the existing adapter has a stack return-address mismatch. The `target`
   line selects the address from the callback table and the `.entrypc.bin`
   sidecar confirms that address.

   **ST0B model registration.** At `0x8C0C7A74` the stage loader indexes
   the environment table at `0x0C1108C0` with the stage's low nibble. Row
   `0x0B` contains file IDs `0x12A` and `0x12B`, which resolve through the
   disc filename table at `0x0C1068AC` to `ST0B_E.POL` and `ST0B_E.TEX`.
   The corresponding floor row at `0x0C110840` is `-1/-1`. The environment
   callback at `0x8C0C78D0` registers the relocated POL slots in order from
   `0xF20`. `0x8C0A2E06` stores the tagged model pointers in the table at
   `0x0C2A1C3C`. The synchronous loader at `0x8C0C76C0` uses the same
   base and order. Thus platform IDs `0xF20..0xF27` select POL slots `0..7`.
   All eight slots are tagged, at offsets `0x790`, `0x8888`, `0x137D8`,
   `0x1AE98`, `0x20530`, `0x2A010`, `0x366D8` and `0x3FF28`. A directed
   Flycast run of the registration loop at `0x0C0C7900` populated all 116
   entries from the extracted and relocated slot table. The checker
   confirmed each pointer was written to the expected initially empty
   entry. The capture ends before the next loader phase, so it tests the
   registration writes without texture uploads. The general replay runner
   continues beyond that capture boundary and reaches the file queue.
   A separate RAM check confirms the same address calculation for all 50
   tagged environment slots in the retained ST0C state 47. A live ST0B
   match is still needed to compare rendering and terrain queries after a
   complete arena load.

   **ST0B platform submission in SDL.** The directed draw probe feeds the
   post-tick region records to the retail draw callback `0x0C08814C`.
   The eight calls into `0x0C0A7662` carry model IDs `0xF20..0xF27`.
   All 16 XF words match the corresponding region matrix after toggling
   the sign of translation Z. The callback replay passes `4/4` on
   registers and RAM. The model descriptors in this probe are intentionally
   empty, so the capture ends before the game submits polygons to the TA.
   `vf3_stage_view_draw_model()` applies the recovered transform for each
   slot, including POL vertices referenced by more than one slot. The SDL
   replay loads the actual `ST0B_E` package and matches all 16,467 indexed
   projections against the captured XF matrices under a shared diagnostic
   camera. The rendered output contains 109,569 non-background pixels.
   **ST0B platform height in SDL.** When `vf3_stage_height()` receives
   the current ST0B region records, it interpolates the `ST0B.CLI` grid,
   selects the first rectangle with the retail edge tolerance, and
   applies that region's matrix to the collision point. The API borrows
   the region records from the current tick. The render submission uses
   the same matrices with its own retail translation-Z conversion.
   The directed height probe calls `0x0C068E0E` with `ST0B.CLI` samples and
   region matrices from the two captured platform ticks. It exercises all
   eight centers, an offset point, points around the first platform edge,
   and a clamped point outside the platforms. The SDL height query matches
   all 24 Flycast results. The full guest-register and RAM replay also
   passes 24/24. The probe sets `FPSCR=0x240001` from the platform tick
   captures because the draw-time trigger can have `SZ` set, which
   changes the width of the terrain routine's `FMOV` instructions.
   A replay sidecar can supply consecutive platform states from an active
   Training match. The SDL loop holds the last sample when a replay ends.
   `--platform-response-preview` enables vertical compliance driven by the
   current actors from the first sampled pose. The standalone wave solver
   and the remaining fighter support inputs are documented below.

   **ST0C boundary probe.** `0x8C0CAB30` calls `0x8C0CA6C6` in the Flycast
   capture. The native probe produces identical actor RAM for both calls
   when seeded with the captured actors, retail point indices and the
   `ST0C.CLI` shape grid. This covers the shape flags at actor `+0x185c`
   and `+0x1890` and the averaged normal at `+0x224c`. The captured segment
   exercises two actors on supported surfaces. Directed captures now
   exercise the 7.5-unit fall threshold and the subsequent round decision.
   The standalone fight still needs to feed the original motion, support and
   scene state into those rules. See [the directed ST0C proof](native_ring_probe.md#directed-st0c-defeat-and-round-decision).

   ```powershell
   python tools/flycast_camera_state.py --mode7-trace `
     extract/analysis/cinematic_director_st01_s26/instruction_trace.bin `
     extract/analysis/cinematic_director_st01_s27/instruction_trace.bin
   python tools/flycast_capture.py --state extract/analysis/st01_camera_dense/data/vf3_33.state `
     --play tools/vf3_play_st01_camera.txt --watch tools/watch/st01_camera_anchors.txt --ram-pairs 12 `
     --out extract/analysis/st01_anchor_live_state33
   python tools/flycast_camera_state.py --anchor-trace `
     extract/analysis/st01_anchor_live_state33/instruction_trace.bin
   python tools/flycast_camera_state.py --inventory --stage 0b tools/emu extract/analysis
   python tools/gap_serve_audit.py --stage-dispatch extract/exe/1ST_READ.unsc.bin --stage 0b
   python tools/golden_batch.py --name st0b_platform --watch tools/watch/st0b_platform_init.txt `
     --out extract/analysis/st0b_platform_return_cases --trace-dir extract/analysis/st0b_platform_return_runs `
     --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 2 `
     --entry-patch tools/oracle/st0b_platform_init.patch --probe-only `
     --run constructor:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
   build/vf3matrixfamily.exe 0x8c087cdc extract/analysis/st0b_platform_return_cases/f_8c087cdc.cases
   python tools/stage_objects.py --init-cases extract/analysis/st0b_platform_return_cases
   python tools/stage_objects.py --tick-fixture extract/analysis/st0b_platform_return_cases `
     tools/emu/flycast-build/data/vf3_47.state extract/analysis/st0b_platform_tick_exec.patch
   python tools/golden_batch.py --name st0b_platform_tick --watch tools/watch/st0b_platform_tick.txt `
     --out extract/analysis/st0b_platform_tick_exec_cases --trace-dir extract/analysis/st0b_platform_tick_exec_runs `
     --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 2 --probe-ops 100000 `
     --entry-patch extract/analysis/st0b_platform_tick_exec.patch --probe-only `
     --run tick:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
   build/vf3matrixfamily.exe 0x0c087e04 extract/analysis/st0b_platform_tick_exec_cases/f_8c087e04.cases
   python tools/stage_objects.py --tick-cases extract/analysis/st0b_platform_tick_exec_cases
   python tools/stage_objects.py --stage 0b --gamedata extract/gamedata
   python tools/stage_objects.py --stage 0b --gamedata extract/gamedata `
     --registration-fixture extract/analysis/st0b_register_models.patch
   python tools/golden_batch.py --name st0b_registration --watch tools/watch/st0b_model_registration.txt `
     --out extract/analysis/st0b_registration_cases --trace-dir extract/analysis/st0b_registration_runs `
     --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 1 `
     --entry-patch extract/analysis/st0b_register_models.patch --probe-only `
     --run registration:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
   python tools/stage_objects.py --stage 0b --gamedata extract/gamedata `
     --registration-cases extract/analysis/st0b_registration_cases
   python tools/stage_objects.py --stage 0c --gamedata extract/gamedata `
     --loader-state tools/emu/flycast-build/data/vf3_47.state
   python tools/stage_objects.py --draw-fixture extract/analysis/st0b_platform_tick_exec_cases `
     extract/analysis/st0b_platform_draw.patch
   python tools/golden_batch.py --name st0b_draw --watch tools/watch/st0b_platform_draw.txt `
     --out extract/analysis/st0b_draw_cases --trace-dir extract/analysis/st0b_draw_runs `
     --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 8 `
     --entry-patch extract/analysis/st0b_platform_draw.patch --probe-children `
     --run draw:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
   build/vf3matrixfamily.exe 0x0c08814c extract/analysis/st0b_draw_cases/f_8c08814c.cases
   python tools/stage_objects.py --draw-inputs extract/analysis/st0b_platform_tick_exec_cases `
     extract/analysis/st0b_draw_cases extract/analysis/st0b_draw_inputs.bin
   build/vf3nativeviewtest.exe --st0b-platforms extract/analysis/st0b_draw_inputs.bin `
     --output extract/analysis/st0b_platforms_sdl.png
   python tools/stage_objects.py --height-fixture extract/analysis/st0b_platform_tick_exec_cases `
     tools/emu/flycast-build/data/vf3_47.state extract/gamedata/ST0B.CLI `
     extract/analysis/st0b_platform_height.patch
   python tools/golden_batch.py --name st0b_height --watch tools/watch/st0b_platform_height.txt `
     --out extract/analysis/st0b_platform_height_fpu_cases --trace-dir extract/analysis/st0b_platform_height_fpu_runs `
     --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 24 `
     --entry-patch extract/analysis/st0b_platform_height.patch --probe-only `
     --run height:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
   build/vf3matrixfamily.exe 0x0c068e0e extract/analysis/st0b_platform_height_fpu_cases/f_8c068e0e.cases
   python tools/stage_objects.py --height-inputs extract/analysis/st0b_platform_height_fpu_cases `
     extract/analysis/st0b_height_inputs.bin
   build/vf3nativeviewtest.exe --st0b-heights extract/analysis/st0b_height_inputs.bin `
     --st0b-platforms extract/analysis/st0b_draw_inputs.bin --output extract/analysis/st0b_platform_height_sdl.png
   python tools/oracle/translate_adapters.py extract/analysis/_empty_caps `
     --watch tools/watch/camera_mode23_recovery.txt --function vf3_camera_mode23_recovery `
     --out extract/analysis/camera_mode23_recovery_adapter.c --reuse-adapter 'src/fight/*.c' `
     --reuse-exclude 'src/fight/camera_mode23_recovery_adapter.c'
   python tools/check_adapter_image.py src/fight/camera_mode23_recovery_adapter.c
   python tools/oracle/translate_adapters.py extract/analysis/_empty_caps `
     --watch tools/watch/camera_dispatch_recovery.txt --function vf3_camera_dispatch_recovery `
     --out extract/analysis/camera_dispatch_recovery_adapter.c --reuse-adapter 'src/fight/*.c' `
     --reuse-exclude 'src/fight/camera_dispatch_recovery_adapter.c'
   python tools/check_adapter_image.py src/fight/camera_dispatch_recovery_adapter.c
   python tools/gap_serve_audit.py --camera-dispatch extract/exe/1ST_READ.unsc.bin
   build/vf3nativestateresolve.exe
   python tools/flycast_capture.py --state extract/analysis/st01_oracle_view_v1/data/vf3_12.state `
     --play tools/vf3_play_st01_camera.txt --watch tools/watch/stage_surface.txt --ram-pairs 16 `
     --out extract/analysis/ring_probe_st0c_s12
   python tools/golden_extract.py extract/analysis/ring_probe_st0c_s12/instruction_trace.bin `
     --out extract/analysis/ring_probe_st0c_s12/pairs
   build/vf3nativeringprobe.exe --st0c extract/analysis/ring_probe_st0c_s12/pairs
   ```

   ```powershell
   python tools/cli_scan.py extract/gamedata/ST0C.CLI `
     --height-map-state extract/analysis/st01_oracle_view_v1/data/vf3_12.state `
     --height-trace extract/analysis/st0c_height/instruction_trace.bin
   python tools/pvr_asset_match.py extract/analysis/p3/ref2_pvr.bin.300 `
     --raw extract/gamedata/CP_SKY09.BIN
   build/vf3ta.exe extract/analysis/p3/ta_fr300.bin 8 0x264000
   python tools/flycast_camera_state.py --sky-sprite `
     extract/analysis/st0c_sky_geometry/pairs/f_0c03f830.ram0.bin
   ```

   Reproduce the entry and exit capture with the retained ST01 savestate.

   ```powershell
   python tools/flycast_capture.py --state extract/analysis/st01_oracle_view_v1/data/vf3_28.state `
     --play tools/vf3_play_st01_camera.txt --watch tools/watch/st01_camera.txt --ram-pairs 6 `
     --trace-instructions --out extract/analysis/st01_camera_recheck
   python tools/flycast_trace_events.py extract/analysis/st01_camera_recheck/instruction_trace.bin `
     --pc 0x8c08f11c --instruction 0x8c06d138 --after 4
   python tools/golden_extract.py extract/analysis/st01_camera_recheck/instruction_trace.bin `
     --out extract/analysis/st01_camera_recheck/pairs
   python tools/flycast_camera_state.py --record `
     extract/analysis/st01_camera_recheck/pairs/f_0c08f11c.ram0.bin `
     extract/analysis/st01_camera_recheck/pairs/f_0c08f11c.exitram0.bin
   python tools/flycast_camera_state.py --profiles extract/exe/1ST_READ.unsc.bin
   python tools/flycast_camera_state.py --profile-header src/native/camera_profiles.inc extract/exe/1ST_READ.unsc.bin
   python tools/flycast_camera_state.py --boundary extract/analysis/st01_oracle_view_v1/data/vf3_28.state
   python tools/flycast_camera_state.py --framing `
     extract/analysis/st01_camera_recheck/pairs/f_0c08ffd0.ram0.bin `
     extract/analysis/st01_camera_recheck/pairs/f_0c08ffd0.exitram0.bin
   python tools/flycast_camera_state.py --diff `
     extract/analysis/st01_camera_recheck/pairs/f_0c08ebe8.ram0.bin `
     extract/analysis/st01_camera_recheck/pairs/f_0c08ebe8.exitram0.bin
   python tools/cli_scan.py extract/gamedata/ST01.CLI `
     --height-map-state extract/analysis/st01_oracle_view_v1/data/vf3_28.state `
     --height-trace extract/analysis/st01_camera_recheck/instruction_trace.bin
   ```

   Inspect the ST01 camera transition and its runtime input separately.

   ```powershell
   python tools/flycast_camera_state.py --modes extract/exe/1ST_READ.unsc.bin
   python tools/flycast_camera_state.py --runtime extract/analysis/st01_camera_dense/data/vf3_33.state
   python tools/flycast_capture.py --state extract/analysis/st01_oracle_view_v1/data/vf3_26.state `
     --play tools/vf3_play_st01_camera.txt --watch tools/watch/cinematic_camera.txt --ram-pairs 8 `
     --out extract/analysis/st01_mode7_recheck
   python tools/flycast_trace_events.py extract/analysis/st01_mode7_recheck/instruction_trace.bin `
     --pc 0x0c0c878c --float-registers
   python tools/golden_extract.py extract/analysis/st01_mode7_recheck/instruction_trace.bin `
     --out extract/analysis/st01_mode7_recheck/pairs
   python tools/flycast_camera_state.py --mode7 `
     extract/analysis/st01_mode7_recheck/pairs/f_0c0c86da.ram0.bin `
     extract/analysis/st01_mode7_recheck/pairs/f_0c0c86da.exitram0.bin
   ```

7. **Minimum playable port (not done):** start directly in an Akira-versus-
   Jacky match on one stage, finish a full best-of-three match, and rematch.
   Include the model, motion, fight rules, controls and audio from milestones
   3–6. A title screen and character select are follow-up scope; the fixed
   matchup keeps this first playable slice small.

8. **Standalone release:** launch the executable with only `vf3port` and the
   VFA archive present. Verify the process has no runtime dependency on the
   physical disc, `rom/`, `extract/gamedata/`, a savestate, emulator, BIOS,
   guest executable, firmware, or generated guest adapter.

## Current implementation

`tools/pack_assets.py` builds the asset-only VFA archive and manifest from
`extract/gamedata`, which is already the output of the one-time ISO extraction.
The current local pack contains 409 data files (674,389,053 bytes) and excludes
the retail and E3 SH-4 executables plus both firmware images. The standalone
Windows target links SDL3 and libiconv statically; `tools/native_port_audit.py`
checks its imports and VFA contents. Its C reader was built separately from
`vf3core` and read a packed DTPK asset successfully. The older `vf3sdl`
research host and its boot-state/disc bundle remain available for RE work; they
are not the architecture of the source-level port.

Build the standalone target with `cmake --preset play` and
`cmake --build --preset play`. On Windows, both presets add MSYS2's
`ucrt64\bin` directory to the compiler process `PATH`; without it `gcc.exe`
can start while its `cc1.exe` child reports missing runtime DLLs. The Release
executable was built successfully with this preset. `native_port_audit.py`
reports no third-party DLL imports and no missing runtime assets:

```powershell
python tools/native_port_audit.py --exe build/play/vf3port.exe --assets build/play/vf3_assets.vfa
```

Run `build/play/vf3port.exe`; it looks for `vf3_assets.vfa` beside the
executable, then in the current directory and `build/`. Pass a VFA path as the
first argument to select another archive.
This option is separate from `VF3_SDL3`, which controls the guest-based
research host.

The native executable now consumes `MKAO_AKI`, `MKAO_WO2`, `ST01`, and
`ST01_E` scenes from the VFA archive and renders their extracted meshes and
textures. The fight state advances on a fixed 60 Hz clock even when rendering
stalls or runs at a different rate; fighter positions interpolate between
those ticks. It starts in the fixed Akira-versus-Jacky match, and its current
blockout round/rematch loop passes a seeded native C gate. Those combat values
are not yet reconstructed from VF3 evidence. Motion playback, recovered fight
rules, sequenced DTPK music and effects, and a full user-played best-of-three/rematch
acceptance run are still required before calling it playable. `vf3sdl` and
the other guest-based tools remain offline research tools; they are not part
of `vf3port`.

`vf3_native_fighter` now carries the retail pose-kind selector for this fixed
pair (Akira 0, Jacky 7). The native host resolves its fighter view from that
selector, and `src/native/pose_data.c` supplies the corresponding kind records
without reading the game executable at runtime. This connects the recovered
type data to the standalone runtime; attachment generation and motion playback
are still separate work.

The recovered column-major matrix multiply is now shared by the native motion
math and attachment renderer in `src/native/matrix.c`. The same module exposes
the verified Z-Y-X angle order, local translation, point transform, and axis
scaling primitives needed by the native attachment builder. It keeps this
math independent of guest RAM and the SH-4 matrix bank.

The same native module now ports `0x8C09DC34` (`unit_triple`): it builds the
heading and pitch basis from the recovered three-component input, composes it
with a caller matrix, and returns the horizontal length and inverse total
length. This is one of the scalar/matrix steps used by `aim_frame`; the
attachment output routine is still being ported.

`vf3_native_matrix_apply_euler_keep_translation()` ports the paired
`0x8C09D480` / `0x8C09D4E6` operation used by both aim-frame builders: apply
the three 16-bit turns in Z-Y-X order, then copy the resulting matrix while
retaining the destination transform's three translation floats. It accepts
ordinary native arrays and does not depend on the guest matrix bank. The
builder still needs its full typed input/output mapping before this primitive
can generate runtime attachment rows.

`vf3_native_matrix_pose_angles()` now ports the native helper sequence from
`0x8C09DA1E`: owner Y, input Z, input Y, then owner X plus the final input
angle, with the destination translation retained. This is the angle-matrix
step `aim_frame_b` invokes before its final attachment composition. Its input
is ordinary native data; the full builder still needs the actor fields and
output mapping that feed it.

`src/native/pose_blend.c` ports the recovered `0x8C091DE6` pose blend over two
26-halfword poses. It advances the blend weight, caps it at 1.0, converts it to
Q14 with truncation toward zero, and preserves the guest's 32-bit multiply/add,
arithmetic shift, and low-halfword store behavior. This is a reusable native
pose operation; its action-record inputs still need to be connected to the
motion and attachment pipeline.

`src/native/collision.c` adds the finite segment-capsule geometry used by the
readable `hitbox_overlap` scan, including per-capsule hit masks and nearest
surface gap. `tools/native_collision_tables.py` extracts the retail 13-entry
mask table and all thirteen 28-radius profiles into the committed
`src/native/collision_tables.inc`; rerunning the tool against the identity
image reproduces the include. `vf3_native_capsule_apply_actor_profile()` uses
the retail actor-kind byte (`+97`) to select radii, the separate mask byte
(`+0x1a20`) to select the distance mask, the `+0x1a04` profile flag to apply
the recovered 1.2 scaling rules, the `+76` bit to gate that distance mask,
and the `+0x1560` byte to preserve already-built radii when requested. The
mask does not disable hit pairs; it only filters the nearest-gap accumulator.
The SDL match preview samples the same animated attachment matrices as the
renderer for active attacks. It builds a subset of body segments using the
retail radius table and the distal bounds of `ROB_AKI.POL` and `ROB_WO2.POL`
slots 34–36. Punches use forearms and hands, kicks use shins and feet, and
throws test hands against the opponent's torso. Both sides use terrain height
and the same X/Z scale as the rendered scene. The grounded separation uses
the two torso radii. The original endpoint producer and move-specific contact
rules remain unresolved. CPU decisions still use the preview attack ranges.

An unblocked kick in the preview uses `MTAKIWOL.BIN` reaction `0x87b`. Its
99-frame cycle comes from the MT descriptor. The lower of the two source foot
anchors clears 0.175 on frames 20–33 after takeoff, reaching 0.723 on frame 28.
The SDL match checks the posed capsules throughout a launch reaction. The
assetless match test still uses the narrow frame window with its simplified
capsules. A follow-up hit keeps the current reaction frame. Standing throws
are rejected during the reaction, and forward attacks require the opponent
to be on the attacker's front side. The move-to-reaction assignment remains
a preview rule.

The standalone match buffers one new attack press during an attack's
recovery. The queued command starts on the first actionable tick and is
cleared if the fighter takes an unblocked hit. A held button produces one
press, and a new punch press can be buffered while kick is still held.

```powershell
.\build\vf3mtmotiondump.exe build/vf3_assets.vfa MTAKIWOL.BIN 0x87b 99 1 99 --verify-source-cycle
.\build\vf3nativefight.exe
.\build\vf3nativeviewtest.exe --fight-contacts build/vf3_assets.vfa
```

With Akira and Wolf 0.45 world units apart, the pose check reports a punch
gap of −0.1339, a gap of +0.7442 after a 1.50-unit depth step, and a follow-up
gap of −0.0248 during the airborne reaction. Negative values indicate overlap.

The following scripted fight uses the standard SDL update, pose and contact
paths. The player advances for 20 ticks, kicks at tick 24 and taps punch
at tick 48, during kick recovery. The kick contacts Wolf at tick 38. The
buffered punch starts at tick 57 and contacts at tick 65, when Wolf's
launch pose is at frame 27. His health goes from 100 to 83 to 73.

```powershell
$pad = for ($tick = 1; $tick -le 100; ++$tick) {
    if ($tick -le 20) { '2' }
    elseif ($tick -eq 24) { '20' }
    elseif ($tick -eq 48) { '10' }
    else { '0' }
}
$pad | Set-Content build/juggle-input.txt -Encoding ascii
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
.\build\vf3port.exe --stage ST0C --frames 100 `
    --physics-input build/juggle-input.txt --physics-trace build/juggle-sdl.csv
```

The [physics audit](native_physics_audit.md) compares the normal SDL fight
tick trace with consecutive original-game checkpoints and reports the first
divergence or a mismatch in setup.

## Next implementation order

The SDL fight binds costume, HUD label and motion bank to each actor. The
selection grid carries all 12 character identities and checks availability
against the loaded fight resources. The motion bank loader accepts a clip
table supplied by the caller. The 12 roster choices launch the SDL fight
preview. Jacky and Sarah face Lau and the other fighters face Pai. The
matchups use the opening's costume assets, observed idle and punch IDs,
authored punch event records, shared preview clips for remaining actions,
and the preview combat engine. The per-match motion package supplies both banks.
Normal Mode defaults to ST09. The bounded fight preview with no title menu
provides the Akira–Wolf fixture for the physics audits.

Run the roster diagnostic against the local neutral Dreamcast captures:

```powershell
python tools/native_menu_replay.py extract/analysis/menu_ref_main_cycle `
    --roster-reference extract/analysis/normal-roster-v1
```

The diagnostic confirms each slot and reports unavailable slots and the
first mismatch in fight setup. Add `--require-playable-roster` to require
all 12 slots to start a fight. Add `--match-flow` to exercise two rounds,
the match result and the return to the main menu in the SDL preview.
Locomotion samples each actor's bound motion bank. The native fight test
checks that two actors of the same kind can receive different step distances.
The neutral captures start against Pai in
ST09 for ten selections, and against Lau in ST0C for Jacky and Sarah.
The local extraction has Dural's `DUR` and `DU2` model packages and paired
motion files. These captures do not reach a Dural fight or unlock event.

The VFA audit checks one motion package per unordered pairing, including
mirror matches and Dural. The local archive passes all 91 offset tables.
The candidate packages also contain the three-slot rows for both opening
motions and the captured punch response in all 12 retail matches. The SDL
fight loader resolves a package from two fighter motion codes and accepts
either filename order. The native audit runs that loader and the MT parser
on all 91 pairs in both actor orders, and checks missing and ambiguous names.
These gates cover loading and clip presence. Per-fighter combat behavior
requires its own comparisons.

```powershell
python tools/normal_fight_probe.py all punch extract/analysis/normal-roster-punch-v1 `
    --reuse --compare extract/analysis/normal-roster-v1 --require-motion-packages
cmake --build build --target vf3motionpairaudit
.\build\vf3motionpairaudit.exe build/vf3_assets.vfa
```

The original SDL fight slice covers Akira and Wolf. Both fighters' standing
punches and kicks use the retail motion IDs, active windows and base damage.
Start with one retail-equivalent matchup, then expand the same replay gates to
the rest of the game. [Normal Mode captures](boot_sdl_intro.md#normal-mode-standing-strikes)

1. **Make Normal Mode comparisons repeatable.** Extend the existing arcade
   and physics replay tools to align both runs by game tick from the same
   fighters, stage, rules, starting state and input. Export both actors'
   inputs, action and motion ID, clip frame, position, life, contact result
   and round state. Record the CPU's decisions or hold them fixed in isolated
   comparisons. Require each fixture to reach the event it is meant to test.
   [Physics audit](native_physics_audit.md)
2. **Recover contact and reaction rules for the four standing strikes.**
   Trace contact through hit classification, damage, hitstop, guard follow-up,
   reaction selection and knockback. Start with Akira's punch and early kick.
   The captured hits take 17 and 30 life from Pai, respectively, and enter
   motions `0x0a3` and `0x60f` on the next game frame. The paired diagnostics
   expose the opponent and origin mismatch with the native Akira–Wolf preview.
   Use clean-hit, counter-hit,
   guard and whiff fixtures to derive the rules. Require exact agreement on
   life, outcomes and transition ticks. Record position and pose tolerances
   from the measured reference behavior.
3. **Match a full Normal Mode match in both roles.** Recover movement and
   floor contact, move selection and command buffering, throws and escapes,
   airborne follow-ups and recovery, CPU decisions, and the round state
   machine. Replay complete matches and rematches with the same inputs and
   settings. Exercise KO, ring-out, timeout and ties in directed cases. Use
   exact tick comparisons for timer, life, outcomes and scene transitions.
4. **Expand the roster, stages and modes.** Wire each fighter's move and
   model data through the verified combat path. Exercise both sides, costume
   variants, stage boundaries and moving terrain with retail captures. Match
   the boot, title, idle demo, character select, remaining modes and options,
   including their available local multiplayer and save flows. Check each
   flow from entry to its first meaningful outcome and return path.
5. **Verify presentation and the standalone release.** Compare camera and
   attachment transforms, projected landmarks, HUD state, frame timing and
   scanout for equivalent game states. Finish fight and menu audio using
   extracted assets, and compare cue order, timing and PCM where the same
   output boundary is available. Record the measured render and audio errors
   per fixture. Run the release with the executable, its host libraries and
   VFA only through keyboard and controller acceptance flows.

The existing `src/fight` coverage ledger describes translated/reconstructed
guest bodies. Readable source ports there are reverse-engineering evidence for
the native C port; generated instruction adapters do not count toward its
playable-runtime milestones. Guest body coverage does not count as completion
of the native game runtime.

### Costume layers in Normal Mode

The live fight draws the original POL cloth panels in their rest shape,
attached to the recovered body rows. This is a preview for fabric motion.
The intro continues to replay its captured simulated vertices. The live
rest panels cover AKI, LAU, AIK, RIK, PA2 and SU2. The PA2 skirt has four
chains at ROB offsets `0x5808`, `0x6150`, `0x47e8` and `0x4f98`. Each
head and its `+0x2c` successor use attachment row 11.

The ST09 Akira–Pai Normal Mode capture at
`extract/analysis/normal-costume-akira-pai-v2` submits all eight PA2 nodes
on every TA update from 813 through 824, along with the four Akira nodes.
PA2 also submits the MKAO slot 23 headdress from return PC `0x0c0b1c78`.
For KA2, JE2, PA2 and WO2, the rigid headwear uses the translations and
Z–Y–X turns from the retail table at `0x0c10f940`. Composing those records
with the corresponding intro head matrices matches the sampled accessory
transforms to within `2.4e-6` per matrix element.

The renderer uses the costumes already selected by the Normal Mode preview.
The original player and CPU costume assignments and simulated strands
remain separate fidelity work. The same-field PA2 intro capture at TA 3093
was byte-identical before and after the live fight change. The native menu
replay entered a fight with all 12 selections.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 825 --reference-title --reference-title-hair `
    --reference-ta-word 0xdeadbeef --arcade-trace --timeout 150 `
    --arcade-pad extract/analysis/normal-roster-v1/akira.pad `
    --out extract/analysis/normal-costume-akira-pai-v2
python tools/native_menu_replay.py extract/analysis/menu_ref_main_cycle `
    --roster-reference extract/analysis/normal-roster-v1 --require-playable-roster `
    --port build/play/vf3port.exe --assets build/play/vf3_assets.vfa `
    --out build/play/normal_cloth_roster
```

### ST09 roof and scenery

Normal Mode TA 824 in `extract/analysis/normal-stage-st09-roof` shows all
15 `ST09.POL` slots submitted at the identity transform, from model
selectors `0xF01` through `0xF0F`. The old SDL path drew the meshes in
submission order with affine UVs. ST09 now uses the shared depth buffer
and perspective-correct UVs for the arena, scenery and fighters. The
same native Akira–Pai input replay before and after the change produces
identical simulation traces.

The ST09 sky page is `CP_SKY0C.BIN`, matched byte for byte at VRAM
`0x264000`. The camera selects tile `0x4223`, with yaw and pitch biases
10240 and 30. At the captured camera's yaw −8191, pitch −120 and lens
8538, the native sky test matches the three sprite rectangles and atlas
endpoints. The main tile is 1279.68 × 370 screen pixels at
`(-1118.43, -37)` in TA coordinates.

The first two `ST09_E.POL` slots are scenery. Callback `0x0C089B02`
submits 32 bird instances. The native constructor reads the recovered
perch positions and advances the pose tables at `0x0C0F6B30`,
`0x0C0F6CA4` and `0x0C0F6CC4` once per three video fields. The standalone
flock uses a private random stream seeded from the captured yaws. The
17-frame Normal Mode comparison matches 544 model selectors and their
matrices with maximum error `1.192e-7`. The takeoff, reverse flight and
return logic comes from `0x8C08984C`. The matched capture covers perched
animation. Flight trajectories, area-specific lighting and the queued
bird calls still need runtime verification or implementation.

The metadata capture below reproduced the draw log, its TA excerpt, and
the RAM checkpoint byte for byte. It used 54 MiB of files versus 762 MiB
for the original full capture. The audit verifies the order and identity
transforms of all 15 arena meshes.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 825 --reference-draw-tas 824 `
    --reference-state-pc 0x0c063d8a --reference-state-ta 824 --arcade-trace `
    --arcade-pad extract/analysis/normal-roster-v1/akira.pad --timeout 75 `
    --out extract/analysis/normal-stage-st09-compact-v2
python tools/st09_stage_evidence.py extract/analysis/normal-stage-st09-compact-v2/reference_draws.txt
cmake --build build/play --target vf3nativeviewtest
build/play/vf3nativeviewtest.exe --st09-sky
```

For the animation comparison, use `--reference-frame 842`,
`--reference-draw-tas 824,825,826,827,828,829,830,831,832,833,834,835,836,837,838,839,840`
and `--reference-state-pc 0x0c08984c` with output
`extract/analysis/normal-stage-st09-birds`. Pass the resulting
`reference_draws.txt` to `tools/st09_stage_evidence.py`.

### Presentation across the thirteen arenas

The standalone fight shares the depth buffer between the floor, the
environment, and both fighters. The stage path now applies PVR culling,
near-plane clipping, perspective-correct interpolation and the sorted alpha
pass to the extracted meshes. ST0B uses the buffer even though its package
table has only the environment pair and CLI file.

The stage setup at `0x8C0C7C50` resolves the sky tile and pitch from
`0x0C110B88` and the yaw from `0x0C111788`. The extended atlas at
`0x0C11ABB0` supplies its pixel size and page. The table at `0x0C0F3DD8`
maps the page to the disc file. Ten arenas have a sky. ST02, ST06 and ST08
have tile `0xFFFF`. ST0D distorts the main sky tile with horizontal strips
driven by the waveform at `0x8C0C4E34` and the displacement table produced
by `0x8C0C5A74`.

Seven arenas share the two-wall callback at `0x8C08B1EA`. Its plane
table at `0x0C0F70C8` controls the camera-dependent fade. The nearby slot
table at `0x0C0F7048` identifies the two wall meshes. The ST02 train slot
is excluded from the static pass because `0x8C08B128` submits it at the
moving track positions when the scene flags allow it. The standalone
fight draws the trains before submitting the two walls. ST0D's floor callback
`0x8C0C7FB6` submits one of four terrain sections from the camera yaw and
translates it at 20-unit boundaries. The sand callback `0x8C085580`
submits a single active pose per emitter rather than the whole ST0D_E bank.

ST01 now loads four bands from ST01_E according to the 274 selectors used
by `0x8C08B38A`. A retail update capture from the state saved at game frame
7800 records the global water counter at 4 before `0x8C08B338` and 5 after;
the stage fields at offsets +12/+14/+16 advance from `(8,0,4)` to `(9,1,5)`.
After reloading that state, the draw callback's counter reads progress
`9,10,10,11,11,...`; TA 10 submits ST01_E slots 76, 196, 315 and 321. Those
are the two water bands, edge and horizon selected by retail phase 10. The
selector tables and the every-other-callback counter transition are verified.
The captured state is already mid-stage, so its phase origin and callback
cadence have not yet been aligned to the native port's fresh fight tick; the
host animation remains a preview on that point.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-build/flycast_v3.exe `
  --state extract/analysis/st01_oracle_view_v1/data/vf3_26.state `
  --play tools/vf3_play_st01_camera.txt --watch tools/watch/st01_water_draw.txt `
  --ram-pairs 8 --out extract/analysis/st01_water_state26
python tools/golden_extract.py extract/analysis/st01_water_state26/instruction_trace.bin `
  --out extract/analysis/st01_water_state26/pairs
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
  --state extract/analysis/st01_oracle_view_v1/data/vf3_26.state --reference-frame 10 `
  --reference-state-pc-series 0x8c08b39a:1:0:1 --reference-state-limit 20 `
  --reference-state-ta 9 --reference-draw-tas 10 --timeout 180 `
  --out extract/analysis/st01_water_phase_boundary10
python tools/native_stage_evidence.py `
  --st01-water-phase-capture extract/analysis/st01_water_phase_boundary10 `
  --st01-water-update-capture extract/analysis/st01_water_state26/pairs
```

ST07 places the 14 pairs of glass panels at the positions used by
`0x8C088B44` and advances each damaged panel through the 17 retail poses.
ST0B uses all eight constructor positions, the water tile banks and the
ten moving props from `0x8C088DBC`. Other stage-specific particles, props
and lighting still require retail comparisons.

Ten arenas presented every tick of the 180-tick D3D11 compute sweep.
ST05, ST0D and ST0E had individual intervals of 323–702 ms in the sweep,
with draw time under 3 ms on the following frame. They presented every
tick in the 300-tick repeats. The runs with complete presentations
measured 59.90–59.97 FPS. The before/after PNG for opening field 3093
is byte-identical.

After restoring the ST05, ST06, ST09, ST0B and ST0F submissions, the
Release D3D11 sweep presented 361 frames through tick 360 in each arena.
The five measured rates were 59.96–59.97 FPS. The full dummy-driver sweep
loaded every arena and captured a frame after 12 fight ticks.

```powershell
python tools/native_stage_evidence.py
python tools/stage_objects.py --init-cases extract/analysis/st0b_platform_return_cases
python tools/native_stage_smoke.py --exe build/play/vf3port.exe --frames 12 --captures build/play/all_stages_images
python tools/native_stage_smoke.py --exe build/play/vf3port.exe --live --frames 180 --camera-traces build/play/all_stages_gpu_verified
```

### ST02 trains

`0x8C08AF50` submits up to eight copies of `ST02_E.POL` slot 2 per track.
The three X coordinates and common height come from `0x8C08AC92`. Each
car is 18 units behind the previous one. The draw clips the track interval
at ±259.999969 units, negates translation Z and uses opposite yaw on
the west track. The update at `0x8C08ACC0` advances the two outer trains
until counter 1798 and cycles the center counter independently modulo 2000.
A round reset restarts the outer counter at 400.

The directed Flycast replay captures 48 model matrices across four draw
calls, including both ends of the track interval and the hidden center
track. It also checks four updates covering ordinary motion, the arrival
counter, the outer stop and the center wrap. The largest absolute matrix
error is `4.371e-8` and all sampled track coordinates match exactly. The
standalone match draws the three tracks and advances them every three host
ticks. ST02's active retail display cadence, train sound and fighter
collision remain open. The D3D11 repeat presented all 720 fight ticks at
59.98 FPS. The run with a final PNG capture averaged 58.11 FPS and included
a 308.54 ms interval. The Normal Mode menu replay reached ST02 with the
stage override.

```powershell
python tools/stage_objects.py --rail-draw-fixture build/play/st02-rail-draw.patch
python tools/stage_objects.py --rail-tick-fixture build/play/st02-rail-tick.patch
$oracle = 'tools/emu/oracle/flycast_capsule_extended_v3.exe'
$seed = 'tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601'
python tools/golden_batch.py --name st02_rail --watch tools/watch/st02_rail_draw.txt `
    --out extract/analysis/st02_rail_draw_cases_v2 --trace-dir extract/analysis/st02_rail_draw_runs_v2 `
    --emulator $oracle --capsule --max-samples 150 --probe-children `
    --entry-patch build/play/st02-rail-draw.patch --run "draw:$seed"
python tools/golden_batch.py --name st02_rail_tick --watch tools/watch/st02_rail_tick.txt `
    --out extract/analysis/st02_rail_tick_cases_v2 --trace-dir extract/analysis/st02_rail_tick_runs_v2 `
    --emulator $oracle --capsule --max-samples 4 `
    --entry-patch build/play/st02-rail-tick.patch --run "tick:$seed"
python tools/stage_objects.py --rail-inputs extract/analysis/st02_rail_draw_cases_v2 `
    extract/analysis/st02_rail_tick_cases_v2 build/play/st02-rail-replay.txt
build/play/vf3nativeviewtest.exe --st02-trains build/play/st02-rail-replay.txt
```

### ST04 fire and sparks

`0x8C084C48` draws one camera-facing flame from 128 animated slots and
up to ten sparks. The previous native pass drew the complete slot bank
at the origin. The flame now uses the original placement at
`(6.25, 7.1999993, -5.9799995)`. The spark constructor and update use the
launch parameters at `0x0C0F4DC8`, the four sprite sizes and the retail
phase and respawn rules. The standalone arena starts a private deterministic
random stream. The active retail match advances the effect once every
three NTSC fields.

The Wolf Training capture verifies 66 model selectors and matrices across
six consecutive draw lists. The maximum absolute matrix difference is
`1.431e-6`. The model audit covers the placements, scales and billboard
orientation. The effect still uses the native stage lighting preview.
The D3D11 repeat presented 601 frames through tick 600 at 59.99 FPS. An
earlier run included a 388.28 ms interval and averaged 57.79 FPS.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1812 --reference-draw-tas 1800,1801,1802,1803,1804,1805 `
    --reference-state-pc 0x0c084c48 --reference-state-ta 1800 --arcade-trace `
    --arcade-pad extract/analysis/training-roster-v1/wolf.pad --timeout 65 `
    --out extract/analysis/st04-scenery-training
python tools/native_stage_evidence.py --st04-fire-capture extract/analysis/st04-scenery-training
```

### ST05 ground leaves

`ST05_E.POL` supplies leaf poses. `0x8C0887E8` subtracts the two fighter
allowances from 400, and `0x8C0881FA` uses a private random stream seeded
at one to distribute the leaves over the CLI floor. The height query
takes the original Z before the draw transform negates it. `vf3port`
now uses that placement and the selected resting pose of each leaf.
The Kage Training capture at TA 1490 verifies all 210 resting selectors and
matrices with maximum error `1.669e-6`. Actor-triggered movement and settling
are now connected to the native fight pose; their same-timeline comparison is
still pending.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1498 --reference-draw-tas 1490,1491,1492,1493,1494,1495 `
    --reference-state-pc 0x0c088868 --reference-state-ta 1490 --arcade-trace `
    --arcade-pad extract/analysis/training-roster-v1/kag.pad --timeout 58 `
    --out extract/analysis/st05-leaves-training
python tools/native_stage_evidence.py --st05-leaves-capture extract/analysis/st05-leaves-training
```

Retail leaf records are 36 bytes apart, with their flags at `+35`. The
constructor at `0x8C0887E8` calls `0x8C0881FA`; the stage update at
`0x8C088840` calls `0x8C0884A8` and `0x8C0886FE` when
`0x0C29BCC0 & 0x00080001` is nonzero. The byte at object `+1` is a 30-tick
cooldown. When it expires, `0x8C0884A8` alternates between the actor pointers
stored in the `+0x10/+0x14` words at `0x0C29BB84` and chooses one of two
36-byte query records at object `+0x100/+0x124`. `0x8C088358` samples that
actor's anchors at `+0x530`, `+0x5F0`, and `+0x1F0`, then submits each against
the query record through `0x8C0882A2`. `0x8C0886FE` advances the leaf records;
its `0x8C0885C4` helper updates airborne leaves and their settling flags. The
draw routine at `0x8C088868` uses flag bit 1 (`flags & 2`) for the resting branch; the other
branch advances the animated leaf pose and can settle a leaf during drawing.

A measured Kage Training series confirms the transition. State checkpoints
at the leaf draw entry and submissions in the following TA give:

| TA | `game_frame` at checkpoint | Resting flags | Moving flags | Draw callers |
| --- | ---: | ---: | ---: | --- |
| 1645 | 1619 | 203 (`2`) | 5 (`1`), 2 (`0`) | `0x8C0888BE`: 203; `0x8C0888E8`: 7 |
| 1670 | 1644 | 208 (`2`) | 2 (`0`) | `0x8C0888BE`: 208; `0x8C0888E8`: 2 |
| 1695 | 1669 | 210 (`2`) | 0 | `0x8C0888BE`: 210 |
| 1740 | 1714 | 205 (`2`) | 2 (`1`), 3 (`0`) | after the draw update: 206 resting, 4 moving |

The direction pulse (`0x10`, polls 3000–3149) starts at game frame 1651,
after the first seven leaves were already active; they settle by frame 1669.
The punch pulse (`0x400`, polls 3160–3164) is at frames 1691–1692. Four
moving submissions appear at TA 1740, after the punch.

The activation helper at `0x8C0884D0` is now resolved from a paired retail
capture. It activates a leaf when its horizontal distance from the current
query point is below `0.5` and its height is below the query ceiling plus one.
The radial factor is `max(0.1, 0.5-distance)`. The helper scales the query's
horizontal vector by twice that factor, and uses the object's LCG byte plus
the same factor for the initial vertical velocity. Leaf 38 provides a numeric
check: distance `0.47507553`, factor `0.1`, random byte `42`, seed
`0xCBA57E2B -> 0xA22A0288`, and initial velocity
`(0.0023584284, 0.0020883635, 0.0025597722)`. The evidence tool reproduces
that vector within `3.5e-10`.

The settling helper at `0x8C0885C4` also matches one observed tick: add the
old X velocity to X, subtract `0.002` from vertical velocity and add that new
velocity to Y, subtract old Z velocity from Z, and multiply X/Z velocities by
`0.92`. Leaf 38's post-tick state matches within `3.9e-7`.

The native host now carries the leaf records, seed, cooldown and alternating
actor history. It reads the same three points from attachment matrices 14, 17
and 1 (`actor+0x530`, `actor+0x5F0`, `actor+0x1F0`), applies the retail facing
reflection to X, and mirrors Z into the query record. `0x8C088358` and
`0x8C0882A2` choose the largest eligible planar movement after the 30-field
startup cooldown. The leaf update uses that query to activate nearby leaves,
then advances gravity, ground contact, spin and the settling pose. Moving
leaves draw from `0xF20 + frame` (slot `frame` of `ST05_E.POL`) with the recovered yaw and the temporary
`+0.02` Y offset; settled leaves use the static slot selected by the spin.

The activation and first settling update are checked against paired retail
states by the evidence commands below. The native actor-to-query mapping and
leaf update are implemented from the recovered anchors and helper behavior.
The combined host timeline remains a preview until it is compared against the
same captured inputs. Reproduce the per-leaf checks with:

```powershell
python tools/native_stage_evidence.py --st05-activation-pair `
    extract/analysis/st05-activation-leaf38-call-ta1722-v1/reference_state.bin.000038.zst `
    extract/analysis/st05-activation-leaf38-entry1697-v1/reference_state.bin.000038.zst
python tools/native_stage_evidence.py --st05-settle-pair `
    extract/analysis/st05-activation-leaf38-entry1697-v1/reference_state.bin.000038.zst `
    extract/analysis/st05-activation-frame1698-v1/reference_state.bin.000000.zst
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1740 `
    --reference-draw-tas 1645,1670,1695 `
    --reference-state-pc-series 0x0c088868:25:0 --reference-state-limit 3 `
    --reference-state-ta 1644 --arcade-trace `
    --arcade-pad tools/vf3_st05_leaf_probe.pad --timeout 180 `
    --out extract/analysis/st05-leaf-series-repro
```

Summarize those checkpoints with:

```powershell
python tools/native_stage_evidence.py --st05-leaf-series `
    extract/analysis/st05-leaf-series-repro 1645 25
```

The post-punch state and complete TA 1740 draw list come from this capture:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 2068 `
    --reference-draw-tas 1740 --reference-state-pc 0x0c088868 `
    --reference-state-ta 1740 --arcade-trace `
    --arcade-pad tools/vf3_st05_leaf_probe.pad --timeout 65 `
    --out extract/analysis/st05-leaf-impact-full
python tools/native_stage_evidence.py --st05-leaf-series `
    extract/analysis/st05-leaf-impact-full 1740 1
```

The captured checkpoint is at game frame 1714. Before drawing, 205 records
have resting flag `2`, two have flag `1`, and three have flag `0`; the draw
list then submits 206 leaves through the resting caller and four through the
moving caller. The five non-resting records are selectors 58, 59, 99, 150,
and 191. This confirms the moving draw path and actor-anchor query inputs.
The host now maps those anchors from the native pose and reproduces the
query/physics updates; the remaining ST05 gap is a same-input host-to-retail
comparison of the complete event.

### ST06 water banks, droplets and splashes

`0x8C0893C0` increments a shared counter and draws slots
`0xF62 + (counter & 63)` and `0xFA2 + (counter & 127)` at identity.
The native renderer submits these two meshes instead of drawing the full
animation banks together. The Taka Training route matches both model
selectors and matrices at TA 1800 through 1805. Those water updates are
four NTSC fields apart in the capture.

The playable port now draws the camera-relative droplets from
`0x8C08AA58` and the five splash emitters from `0x8C089348`.
`0x8C08A934` sets the droplet budget from the fighters' IDs.
`0x8C08A9F6` advances the ten drift phases, falls by 0.01 units per update
and re-emits droplets below y = 2. The camera yaw picks the mesh from
`0xF5E..0xF61`. `0x8C089186` warms up the five emitters for 60 updates.
`0x8C089270` maintains their lifetimes, model sequences and emission order.
The three nearer emitters also release a longer spray on a separate timer.

The Taka Training captures at TA 1800..1802 and 1805..1806 match all 1,694
selectors and matrices with a maximum component error of `7.153e-7`
world units. They include 300 droplets per draw, a change from 38 to 42
splash meshes and a droplet respawn using the previous camera sample.
The standalone scene uses a private RNG and zero external wind, matching the
wind measured in these frames. The rendering check covers model selection
and transforms. Lighting and pixel equivalence remain open.
The Normal Mode menu replay entered the arena with Taka and Pai. Its
live D3D11 run presented 601 frames over a 600-tick interval at
60.00 FPS, with a median stage draw cost of 0.47 ms.

```powershell
$capture = "extract/analysis/st06-scenery-training"
foreach ($ta in 1800,1801,1802,1805,1806) {
    $out = if ($ta -eq 1800) { $capture } else { "$capture-$ta" }
    $drawTas = if ($ta -lt 1805) { "1800,1801,1802,1803,1804,1805" } else { "1805,1806" }
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-metadata --reference-frame 1812 --reference-draw-tas $drawTas `
        --reference-state-pc 0x0c0893c0 --reference-state-ta $ta --arcade-trace `
        --arcade-pad extract/analysis/training-roster-v1/tou.pad --timeout 68 --out $out
}
python tools/native_stage_evidence.py --st06-water-capture extract/analysis/st06-scenery-training
python tools/native_stage_evidence.py --st06-spray-captures $capture "$capture-1801" "$capture-1802"
python tools/native_stage_evidence.py --st06-spray-captures "$capture-1805" "$capture-1806"
```

### ST0F swimmers

The callback at `0x8C089F8E` draws two swimmers. The native scene uses
their constructor positions from `0x0C0F6CF8`, selects one mesh per swimmer
from the tables at `0x0C0F6F64`, and advances their positions, turns and
tilts with the update at `0x8C089E30`. The Aoi Training capture verifies
12 model matrices over six consecutive fields of game logic at maximum
error `3.815e-6`. The audit also compares all 512 motion table entries
with the retail image. The standalone scene uses its own deterministic
initial random stream. The separate particle callback at `0x8C085250` is
called in two additional windows, but its retail particle queue count is
zero at TA 1800 and TA 2934. No particle submissions occur across TA 1800–1805
or 2934–2939, including the Aoi input window at 2934. The callback therefore
has no active records in these samples; the guest action that populates its
queue is still unresolved.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1812 --reference-draw-tas 1800,1801,1802,1803,1804,1805 `
    --reference-state-pc 0x0c089f8e --reference-state-ta 1800 --arcade-trace `
    --arcade-pad extract/analysis/training-roster-v1/aik.pad --timeout 60 `
    --out extract/analysis/st0f-scenery-training
python tools/native_stage_evidence.py --st0f-swimmers-capture extract/analysis/st0f-scenery-training

$particleCapture = @(
    '--emulator', 'tools/emu/flycast-ref-build/flycast.exe',
    '--hle-bios', '--reference-metadata', '--arcade-trace',
    '--arcade-pad', 'extract/analysis/training-roster-v1/aik.pad',
    '--timeout', '120'
)
python tools/flycast_capture.py @particleCapture --reference-frame 1812 `
    --reference-state-pc-series 0x0c085250:1:0:0 --reference-state-limit 1 `
    --reference-state-ta 1800 --out extract/analysis/st0f-particle-state1800
python tools/flycast_capture.py @particleCapture --reference-frame 1812 `
    --reference-state-pc-series 0x0c085250:1:0:1 --reference-state-limit 10 `
    --reference-state-ta 1800 --reference-draw-tas 1800,1801,1802,1803,1804,1805 `
    --out extract/analysis/st0f-particle-probe
python tools/flycast_capture.py @particleCapture --reference-frame 2950 `
    --reference-state-pc-series 0x0c085250:1:0:0 --reference-state-limit 1 `
    --reference-state-ta 2933 --out extract/analysis/st0f-particle-state2934
python tools/flycast_capture.py @particleCapture --reference-frame 2950 `
    --reference-state-pc-series 0x0c085250:1:0:1 --reference-state-limit 20 `
    --reference-state-ta 2933 --reference-draw-tas 2934,2935,2936,2937,2938,2939 `
    --out extract/analysis/st0f-particle-attack
python tools/native_stage_evidence.py --st0f-particle-captures `
    extract/analysis/st0f-particle-state1800 extract/analysis/st0f-particle-state2934 `
    extract/analysis/st0f-particle-probe extract/analysis/st0f-particle-attack
```

### ST0D desert strips and sand

The cold Training route using `training-roster-v1/rik.pad` reaches ST0D
with Taka-Arashi on both sides. TA 1638 captures one terrain section and 12
visible sand emitters from 13 object records. The sand velocities, bounds
and animation masks come from `0x0C0F55C4`. The port now runs the
`0x8C08538C` constructor from the captured initial RNG seed and uses the
`0x8C0853E6` update for the two-frame pose cadence, motion bounds,
distance checks, and pose-bank selection. It computes terrain height in
world space and retains the billboard yaw from the update. The native
RNG stream is local to the stage. The sample windows operate below the
retail threshold at `0x0C1FD760` that holds inactive emitters, so the
standalone path uses that observed below-threshold state.

The waveform comparison checks all 384 integer displacements against the
captured RAM table. The largest difference across the 160 floating
coefficients is 1.34e-6. The native renderer gate compares all 29 visible
sky strips at the captured yaw, pitch and lens with tolerance 0.001 px
for their X coordinates. The sand comparison verifies the constructor's 13
positions and ages, then checks 130 emitter states and 125 model matrices
at TA 1638–1640, 1667–1670 and 1838–1840. The largest matrix component
error was `4.768e-7`. The middle window crosses a cloud reset at the
distance threshold and includes the suppressed pose while the camera
remains nearby.
The Normal Mode route with Taka-Arashi and Pai held 60.01 FPS in the final
D3D11 run over 600 fight ticks, with a median stage draw cost of 0.49 ms
and no skipped presentations.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 1641 --reference-title --reference-draw-tas 1638,1639,1640 `
    --reference-state-pc 0x0c063d8a --reference-state-pc 0x0c0c5ba0 --reference-state-ta 1638 `
    --arcade-pad extract/analysis/training-roster-v1/rik.pad --arcade-trace --timeout 120 `
    --out extract/analysis/st0d-rik-training-1640
python tools/native_stage_evidence.py --st0d-capture extract/analysis/st0d-rik-training-1640
$analysis = "extract/analysis"
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1642 `
    --reference-state-pc 0x0c08538c --reference-state-pc 0x0c0853d0 `
    --arcade-pad "$analysis/training-roster-v1/rik.pad" --arcade-trace --timeout 85 `
    --out "$analysis/st0d-sand-init"
$windows = @(1638..1640; 1667..1670; 1838..1840)
foreach ($ta in $windows) {
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-metadata --reference-frame ($ta + 4) --reference-draw-tas "$ta" `
        --reference-state-pc 0x0c085580 --reference-state-ta $ta `
        --arcade-pad "$analysis/training-roster-v1/rik.pad" --arcade-trace --timeout 90 `
        --out "$analysis/st0d-sand-$ta"
}
python tools/native_stage_evidence.py --st0d-sand-init "$analysis/st0d-sand-init"
foreach ($range in @(@(1638,1640), @(1667,1670), @(1838,1840))) {
    $captures = ($range[0]..$range[1]) | ForEach-Object { "$analysis/st0d-sand-$_" }
    python tools/native_stage_evidence.py --st0d-sand-captures $range[0] @captures
}
build/play/vf3nativeviewtest.exe
```

### ST0D combat dust

Stage object 11 samples fighter attachments 14 and 17 for shoe trails and
attachment 11 for landing dust. The native port updates the object with the
fight poses and draws it between the terrain and the airborne sand clouds.
The surface probe at `0x8C06938C` follows the `ST0D.CLI` shape lists and uses
the surface flag `0x1000` to select the alternate 32-model bank. The two
fighter allowances at `0x8C0F5A58` reduce the particle capacity from 250.
The update retains each shoe's previous position and uses the object's own
RNG stream and pose lifetimes.

The active Training windows advance by approximately 10,009,216 SH-4
cycles per update, or three NTSC fields. The standalone renderer presents
each field and advances both dust and sand on every third eligible field.

The cold Taka-Arashi Training captures cover 31 submissions at TA 1693–1696 and
1838–1840. Replaying the first window checks shoe emissions, RNG progression,
particle lifetime, model selector and transform through four ticks. Maximum
matrix error across both windows is `7.451e-9`. A separate Taka-versus-Taka
capture now covers the landing burst at `0x8C085CDC`. At TA 1877, particle
record 9 is free and the RNG seed is `0x76766f65`; at TA 1878, the retail helper
fills that record, and the seed is `0x5cbc8a06` after five advances (four shoe
trail samples and the burst). The new particle is at
`(2.34283972, 0.89096910, -1.36942565)`, with life `6.76399946` after the
same-tick aging step. Replaying both captured states through the native dust
simulation checks 19 particle matrices over two ticks with maximum matrix
error `0`. A breakpoint in the standalone Normal Mode run with Taka-Arashi
versus Pai confirmed an active dust particle reaching the renderer at world
position `(1.192434, 0.736859, 0.080000)`.

The final D3D11 run presented 601 frames over 600 fight ticks at 60.00 FPS,
with a 0.46 ms median stage draw and zero skipped presentations. The first
run had a 539 ms update at tick 82 and skipped 14 presentations. Its stage
draw at that tick took 0.53 ms.

```powershell
$analysis = "extract/analysis"
foreach ($ta in 1693..1696) {
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-metadata --reference-frame 1700 --reference-draw-tas "$ta" `
        --reference-state-pc 0x0c086178 --reference-state-ta $ta `
        --arcade-pad "$analysis/training-roster-v1/rik.pad" --arcade-trace --timeout 85 `
        --out "$analysis/st0d-dust-$ta"
}
$captures = 1693..1696 | ForEach-Object { "$analysis/st0d-dust-$_" }
python tools/native_stage_evidence.py --st0d-dust-captures 1693 @captures
$captures = 1838..1840 | ForEach-Object { "$analysis/st0d-sand-$_" }
python tools/native_stage_evidence.py --st0d-dust-captures 1838 @captures

$route = 'build/play/st0d-normal-live-input.txt'
@(80,80,0,8,0,10,10,0,8,0,10,0,2,2,0,10,0,100,0,20,0) + (@(0) * 600) |
    Set-Content -Encoding ascii $route
build/play/vf3port.exe --stage ST0D --title --frames 621 --physics-input $route `
    --camera-trace build/play/st0d-dust-normal-live.csv
python tools/native_stage_smoke.py --summarize-camera build/play/st0d-dust-normal-live.csv `
    --tick-range 21 621
```

Capture the landing event with the reusable input schedule in
`tools/vf3_st0d_landing_probe.pad`:

```powershell
foreach ($ta in 1877..1878) {
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-metadata --reference-frame 1900 `
        --reference-state-pc 0x0c086178 --reference-state-ta $ta `
        --reference-draw-tas $ta --arcade-pad tools/vf3_st0d_landing_probe.pad `
        --arcade-trace --timeout 180 --out "extract/analysis/st0d-dust-burst-$ta"
}
python tools/native_stage_evidence.py --st0d-dust-captures 1877 `
    extract/analysis/st0d-dust-burst-1877 extract/analysis/st0d-dust-burst-1878
```

### ST0B wave and buoyancy

The water object at `0x8C088DBC` submits a central patch and 31 outer
patches from distinct banks of 32 meshes. The same pose index selects the
height of ten props, and four of those submissions also rotate around Z.
The water pose index advances every three stage updates. The captured
Training callback runs once per three NTSC fields during active play.
The 12-frame comparison matches 504 selectors and matrices at maximum
error `5.96e-8`.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 1813 --reference-draw-tas 1800,1801,1802,1803,1804,1805,1806,1807,1808,1809,1810,1811 `
    --reference-state-pc 0x0c088dbc --reference-state-ta 1800 --arcade-trace `
    --arcade-pad extract/analysis/training-roster-v1/jac.pad --timeout 48 `
    --out extract/analysis/st0b-water-training
python tools/native_stage_evidence.py --st0b-water-capture extract/analysis/st0b-water-training
```

ST0B advances its eight rigid platforms in the standalone fight. The
constructor places the regions at the retail origins. The update samples
the wave at each transformed corner, applies buoyancy with each region's
mass, damps linear and angular motion, and advances the wave phase by
−10 per tick. The end platform uses its distinct corner layout from
`0x8C08801C` and `0x8C088020`. Drawing and terrain height consume the same
current transforms. Resetting a round restores the constructor state.

The force accumulator also accepts the retail contact points and vertical
loads when supplied. In two directed Flycast calls with starting phases 0
and 100, the standalone solver agrees with all 16 platform updates on the
sampled rotation and height components. The maximum absolute difference
is 1.31e-10. The default fight adds loads from pose rows 4 and 9. This mapping
comes from the retail ST0B checkpoints at `0x0C087E4E` in
`extract/analysis/st0b_walk_before_platform_v1`: active contact pairs 4/5 and
11/12 track rows 4 and 9. Across frames 1783–1810, pair-center distances
stay at or below 0.061001 and 0.010001 units; rows 14 and 17 are at least
0.907861 and 1.108064 units away. The first fighter's pairs are active in
24 and 26 of 28 checkpoints; both pairs are active in all 28 checkpoints for
the second fighter. Reproduce the comparison with
`python tools/st0b_support_contact_audit.py extract/analysis/st0b_walk_before_platform_v1 --verify-pair-centers`.

`0x8C0A985E` loads fighter mass from offset 28 of the records indexed by
`0x0C11D8E8`. The port applies the 100-unit cap from `0x8C087BF8` and the
normal force multiplier from `0x8C087B80`. The native match uses rows 4 and 9
as the two support origins, with the lower support carrying kicks. It still
does not reproduce the retail 28-point contact mask or its landing impulse,
so this remains a support preview. Recorded replay and the compliance preview
remain available.

The Release build presented 601 frames through tick 600 in the ST0B
D3D11 compute run, at 59.98 FPS. The update median was 0.33 ms, and the
SDL height gate matched all 24 directed terrain queries. In a directed
95-tick native match, holding Guard for 45 ticks changed the floor height by
up to 0.00013542 units at the same sampled fighter X/Z, compared to neutral
input. The D3D11 build with live shoe loads ran at 59.98 fight ticks/s and
59.88 presented FPS in a 600-tick run.

```powershell
python tools/stage_objects.py --tick-cases extract/analysis/st0b_platform_tick_exec_cases
build/play/vf3nativeviewtest.exe --st0b-motion
build/play/vf3nativeviewtest.exe --st0b-platforms extract/analysis/st0b_draw_inputs.bin --st0b-heights extract/analysis/st0b_height_inputs.bin
python tools/native_stage_smoke.py --exe build/play/vf3port.exe --live --frames 600 --camera-traces build/play/stage-reactions ST07 ST0B
```

### ST07 glass breakage

The updater at `0x8C0889B8` starts an eligible panel when the squared
planar distance from an actor's root is at most 0.5. Its age rises from 1
to 16 and stays at 16. The draw at `0x8C088B44` uses the second frame model
at age 16 and indexes the glass overlay by age. The asset audit checks all
14 frame pairs and all 17 overlay slots against the image. The standalone
fight resets the panels with each round and maps native launch, knockout
and configured throw reactions to the original eligibility predicate
as a preview. The original predicate uses actor `+0x48` bits 12 or 17
together with actor `+0x00` bit 18.

With the stock Akira/Wolf matchup, this sequence reaches the center rear
panel. At native tick 141, the kick moves the defender's root to
(0.574616, −2.784376) and `glass_mask` changes from 0 to 4. At tick 156,
`broken_glass_mask` becomes 4 and remains there through tick 175.
The 600-tick D3D11 run presented at 59.98 FPS.

```powershell
New-Item -ItemType Directory -Force build/play/stage-reactions | Out-Null
$inputs = (@('8,8')*16 + @('0,0')*6)*3 + @('1,2')*22 + @('0,0')*8 + @('2,2')*23 + @('0,0')*8 + @('20,0') + @('0,0')*120
$inputs | Set-Content build/play/stage-reactions/directed.txt
build/play/vf3port.exe --stage ST07 --frames 175 --physics-input build/play/stage-reactions/directed.txt --physics-trace build/play/stage-reactions/impact.csv
python tools/native_stage_evidence.py
```

## Minimum playable acceptance

- Launch `vf3port` with only the executable and VFA asset pack available.
- Run one full 1P-vs-CPU match and rematch using keyboard and gamepad input.
- Render actual fighter and stage assets with their native motion data.
- Play audible game audio sourced from the extracted assets.
- Keep all shipped game behavior in readable native C; the runtime must not
  execute SH-4 code, generated instruction adapters, emulator state, or disc
  services.

Full retail parity requires the game flows and content in the implementation
order to pass their comparisons. Record any remaining visible, audible or
gameplay differences with the fixture that reproduces them.

## Akira's torso and waist

The SDL fight used the tagged meshes selected in the second pass of
`0x8c0b1550`. The original also draws indexed strips in its first pass through
`0x8c0b1a46`, `0x8c0a76ec`, and `0x0c0568a0`. Three records in
`ROB_AKI.POL` slot 0 supply the torso continuation and the waist.

| Attachment row | POL node | Source vertices | Strip triangles | Texture descriptors |
| --- | --- | --- | --- | --- |
| 0 | `0x0c18` | 57 | 57 | 13, 14 |
| 10 | `0x2420` | 22 | 22 | 13, 14 |
| 11 | `0x2e28` | 61 | 89 | 6, 5 |

The retail queue keeps row 0's transformed vertices when it pops before
row 10. Row 11 follows row 10 in that buffer. The signed indices in
rows 10 and 11 go as low as −49 and −17, respectively. The SDL draws each
corner with the attachment matrix of its source vertex. The Akira torso
uses its original mesh extent with the continuation present.

The file and live RAM agree on all 140 vertex records and all 69 strips,
including the signed indices and UV words, in Flycast states 47 and 48.
The SDL replay checks all six batches and 168 triangles in guard and punch
poses. The motion player and SDL lighting still use their existing preview
paths. Other first-pass nodes are outside this torso and waist change.

```powershell
python tools/flycast_fighter_links.py extract/analysis/flycast_pose_capture_s26_v1/data/vf3_47.state --actor 0x0c1fefe4 --pol extract/gamedata/ROB_AKI.POL --rows 0 10 11 --strips --opcodes
build/vf3nativeviewtest.exe
build/vf3port.exe --stage ST01 --frames 75 --capture extract/analysis/akira_waist_linked_torso.png
```

The attachment preview can run twice on the same matrix and scene exports
from `flycast_attachment_matrices.py`. Use `--fighter akira` for the combined
pass and add `--tagged-only` for the tagged meshes alone.

## Wolf's articulated body

Slot 0 of `ROB_WO2.POL` supplies thirteen indexed nodes. The first
display pass at `0x8C0B17C8` also draws five rows through model selectors.
The previously integrated five nodes at the waist left eight indexed
nodes absent from SDL, including the shoulder, sleeve and knee joins.
The native draw path now submits all thirteen indexed nodes alongside
the selected rigid meshes.

| Attachment rows | POL node offsets | Source vertices | Strip triangles |
| --- | --- | ---: | ---: |
| 0 | `0x0ce0` | 61 | 60 |
| 2, 3, 4 | `0x0fa0`, `0x1828`, `0x1ad0` | 84 | 120 |
| 6, 7, 8 | `0x1d80`, `0x2620`, `0x28c8` | 84 | 120 |
| 10, 11 | `0x2d58`, `0x3668` | 86 | 88 |
| 12, 13 | `0x3b28`, `0x3e08` | 48 | 48 |
| 15, 16 | `0x42c8`, `0x45a8` | 48 | 48 |

The game saves the queue after rows 0 and 11. Rows 2 and 6 each restore
and save the jacket boundary, row 10 restores that boundary for the waist,
and row 15 restores the pelvis boundary for the other thigh. The decoder
resolves signed indices against those same queue positions. All 411 raw
vertex records and 147 strips match Flycast states 47 and 48. The SDL test
checks 484 projected triangles and their source attachment rows in guard
and punch poses. Wolf's arm and leg joins now use the shared vertex
references directly. The existing hem adjustment remains in the standalone
preview, which still uses preview poses and lighting.

```powershell
python tools/flycast_fighter_links.py extract/analysis/flycast_pose_capture_s26_v1/data/vf3_48.state --actor 0x0c20138c --pol extract/gamedata/ROB_WO2.POL --strips --queue
build/vf3nativeviewtest.exe
build/vf3port.exe --stage ST0C --frames 112 --capture extract/analysis/wolf_complete_st0c.png
```
