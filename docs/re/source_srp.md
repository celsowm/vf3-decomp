# Source decomposition

`python tools/c_file_sizes.py --top 40` inventories the repository's own C
files under `src/` and `tests/`. On 2026-12-12, before the fighter-view split,
2,729 files still exceeded 1,000 lines. They contained 7,481,681 lines;
even an ideal split with no additional declarations needed at least 9,155
translation units. Most of the largest files are generated SH-4 adapters,
not hand-written modules with independent responsibilities.

The first manual splits separate the ARM7 instruction interpreter
(`src/sys/arm7.c`, 965 lines) from its block timing (`arm7_timing.c`) and
instrumentation (`arm7_trace.c`), and the diagnostic pose rig
(`src/native/motion_preview_rig.c`) from the retail pose player
(`src/native/motion_pose.c`, 864 lines). The ARM7 firmware INIT replay, AICA
service replay, motion-pose, row-0, aim and title-render tests passed after
the splits; the TA 1853 native title capture was pixel-identical before and
after the pose split.

The former 1,651-line `fighter_view.c` now separates fighter assets and draw
submission (`fighter_view.c`, 696 lines), software rasterization and shadow
volumes (`fighter_raster.c`, 329 lines), and stage projection, sky and wall
rendering (`stage_view.c`, 618 lines). Internal raster operations and common
projection constants are declared in `fighter_view_internal.h`. The native
view, wall-alpha and title-overlay tests pass; title captures at TA 173 and
1853 were pixel-identical before and after the split. Every C file in
`src/native` and `src/sys` is now under 1,000 lines.

The native SDL port's former 2,437-line host now has 961 lines. Its title
asset/track lifetime and title-scene playback are in
`native_port_title_assets.c` and `native_port_title_scene.c`; input, command
line, and presentation have separate modules, and fight HUD text belongs to
`native_port_hud.c`. The title captures at TA 173, 397, 1193 and 1853 are
pixel-identical across the split. The native view, wall and title-overlay
tests pass.
`vf3nativeinputtest` also exercises held and released keys and the rematch
edge after input was separated from the window loop.

The native fight tick keeps round and match transitions in `fight.c`.
`fight_input.c` reads and buffers commands, `fight_combat.c` resolves
contacts and reactions, `fight_movement.c` handles ground movement and
spacing, `fight_pose.c` advances pose state, and `fight_cpu.c` makes
opponent decisions (the default preview; `retail_cpu.c` bridges the recovered
retail AI, see [CPU AI notes](cpu_ai_recon.md)). The public `fight.h` API stays the same. Native fight
and posed-contact tests pass. The old and new SDL executables produced 24
byte-identical traces covering 2,028 ticks, including a CPU rematch.

The separate machine host `sdl3_host.c` is now 999 lines; its command line and
native-bundle search live in `sdl3_options.c`, and the AICA field mixing, WAV
tap and SDL audio stream live in `sdl3_audio.c`. The defaults are unchanged
(60 fps, 200,000-step slice, GBR `0x0C16B880`, the scheduler and `0x8C004000`
entries). `vf3sdl --preview-pvr <state> --dump-frame` still writes the 640x480
frame, `--headless --frames 30 --wav-out` writes 22,072 audio frames, and
`--help`/`--frames nope` still exit 2 with the same messages;
`vf3sdlinput` passes.

The 1,528-line `render/pvr2.c` now separates the device from the rasteriser:
`pvr2_device.c` owns allocation, the register file, the VRAM path decode, the
frame-bank scanout and the ARGB conversion, and `pvr2_texture.c` owns texture
addressing, twiddling, texel decode and filtering; `pvr2_internal.h` carries
the register offsets and the shared texture description. `pvr2.c` (813 lines)
keeps the vertex pipeline, blending, depth and draw lists. Evidence: the seven
`vf3pvr --self-test` checks pass, and a replay of
`extract/analysis/hud_active_reference` (914,633 TA blocks, 44,187 primitives,
312,429 triangles) is byte-identical to the pre-split binary's PPM
(SHA-256 `DD765F6CBDD1CD6BC56B8CAC22091822CEC3591FCACD66CA3CE1DA28557D75EE`).

The 2,379-line `fight/matrix_family.c` is now 874 lines: the dispatch chain
and its public entry points. The guest's memory view (the identity image, the
store queues and the register-bank load/store/move) moved to
`matrix_family_memory.c` (159 lines), the register-bank macros and the small
stack/FPU helpers live in `matrix_family_internal.h`, and the 1,327 lines of
per-entry prototypes became `matrix_family_chain.h` (1,337 lines with its
guard). Every moved block is
byte-identical to the text it came from; the full 396-target build passes, and
the chain still serves the readable and generated entries (`recordkindoracle`
8/8, `stateflagoracle` 341/341, `nativeviewtest`, `vf3pvr --self-test` and
`vf3sdlinput` all pass).

The 1,482-line `fight/native_tick.c` is now 850 lines. The AICA side - the
register file, sound RAM, ARM7 boot and the stereo mixer the host feeds its
stream and `--wav-out` tape from - moved to `native_aica.c` (499 lines), and
the entry tracer (`VF3_TRACE_ENTRIES` / `VF3_TRACE_ONLY`) to
`native_tick_trace.c` (88 lines); the machine struct, AICA macros and the
cross-module externs are in `native_tick_internal.h`. The moved bodies are
unchanged apart from losing file-local linkage. Evidence: the AICA model
replay, ARM7 replay, mixer replay (14,446 frames sample for sample), native
audio replay and the live-ARM7 diagnostic all pass. The one-tick replay
(`build/vf3 <golden_tickx>`) cannot run in this workspace because the
`golden_tickx_*` corpora are not part of the evidence bundle.

The 2,049-line `tests/native_view_replay.c` is now 357 lines of option parsing
and scene rendering. The checks split by subject: title overlay/camera/
placements/part queue (`native_view_title.c`, 208 lines), stage and camera
(height map, filter, framing/orbit/motion, depth and wall blends, ST0C/ST01
skies, ST0B platforms, `native_view_stage.c` 698 lines), fighter projection/
assembly/links/contacts (`native_view_fighter.c`, 460 lines) and the motion
clock plus title hands (`native_view_motion.c`, 189 lines). The shared asset
loader, scene loader, pose-dump reader and slot/draw plumbing moved to
`native_view_support.c` (134 lines) behind `native_view_support.h`; the only
text change is the `static` those eight helpers lost so the other units can
call them, and `draw_st0b_platforms`/`check_st0b_heights` keep their `bool`
results. Evidence: `vf3nativeviewtest` renders the same 288,605 textured
pixels as before the split, and `--wall-alpha`, `--title-camera`,
`--title-overlay`, `--title-placements` and `--fight-contacts` still pass.

Generated adapter files cannot safely be divided at arbitrary C line numbers:
their labels, switch dispatch, ownership/claim arrays and chain order are
part of the guest execution model. `tools/oracle/translate_adapters.py`
already has `--split-size`, which bounds blocks rather than lines. A
line-limited generator needs to account for emitted declarations and router
overhead, retain claim semantics and prove coverage/replay for each family.
Do not regenerate `vf3_c95_adapter.c` until its documented alias issue is
resolved. The 1,000-line target remains open for generated files and for the
remaining hand-written ones: the large fight modules (`fight26_mod.c`,
`g782ea.c`, `f076c00.c`, `c678e.c`).
`clip_strip_writers.c` looks like a split candidate by name but is
a generated adapter ("Generated with tools/oracle/translate_adapters.py"), so
it falls under the rule above.
