# SDL fight HUD

`vf3port` draws the fight status from the original assets in the VFA pack.
The HUD renderer uses typed fight state directly and has no dependency on
the guest memory layout.

| Element | Retail code or table | Asset |
| --- | --- | --- |
| Life gauges | `0x8C080CDC` passes the two cursors and 26 cells to `0x8C0C2260`. That routine uses 25 intervals of eight logical pixels and one cap. Its lookup at `0x8C0C24F0` selects gradient, empty, and full tiles. | `CP_GM_J.BIN`, cells `0x40D7` and `0x40D8` |
| Fighter names | `0x8C080AB4` uses the fighter kind to index `0x0C0F4276`. | `CP_GM_J.BIN`, `0x40FF` and `0x4114` |
| Round markers | `0x8C080D14` places the markers in two-cell intervals and selects empty or earned cells per side. | `CP_GM_J.BIN`, `0x4128` through `0x412B` |
| Timer | `0x8C080BB6` places the plate at cursor `0x0136`. `0x8C080C16` places the two 16×24 digits at `0x01B8` and `0x01BC`. | `CP_GM_J.BIN`, `0x4126`, and `CP_ASC.BIN+0x48000`, font `0x4003` |
| Round result | `0x8C07EC92` chooses the English K.O., ring-out and timeout cells. `0x8C07E984` supplies the draw cell. | `CP_GM_J.BIN`, `0x40C4`, `0x40CA`, `0x40D1`, `0x40C5` |
| Round and Ready | The round number uses font `0x402E`. `0x8C07E998` has Ready at cursor `0x0A2E`. The game flies Round in; the port shows it still. | `0x40C7`, `0x40C0`, `CP_ASC.BIN` digits |
| Excellent, You Win, You Lose | `0x8C07EACC` when the winner was not touched, and `0x8C07ED38`. | `0x40C2`, `0x40CE`, `0x40CF`, `0x40D0` |
| Continue and Game Over | Cursor `0x0A24`; the count, 9 to 0, is at `0x0E3C` in font `0x402D`. | `0x40C3`, `0x40C1`, `CP_ASC.BIN` digits |
| Stage number | `0x8C080E60`, on the side without a player. | `0x40C9`, font `0x4001` |

ST01 state 28 has HUD scale `(1.29, 1.25)`, offset `(0, 8)`, and row
bias 1 at `0x0C10B7FC`. The host maps the resulting 640×480 coordinates to
the centered 720×540 viewport. On a wider window the port adds
gauge intervals, so the gauges, names and stage number reach the screen's
edges; the original has 25 on its 4:3 screen. Life and clock inputs use the standalone
simulation's percentage health and tick counter.

The attract frame verifies the assets even though it suppresses the combat
HUD. Flycast uploads the full `CP_GM_J.BIN` at VRAM `0x1E4000`. The
256×256 ARGB1555 font page used in its AM2 sprite at VRAM `0x5A9880` is
the corresponding 128 KiB range of `CP_ASC.BIN`. The status layout is
recovered from the executable and sprite globals. A player-controlled
Flycast frame for a pixel comparison remains open, as do the title,
character selection and the original timing of round transitions.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe --state extract/analysis/st01_oracle_view_v1/data/vf3_28.state --reference-frame 35 --out extract/analysis/st01_hud_recheck --timeout 5
python tools/pvr_asset_match.py extract/analysis/st01_hud_recheck/reference_pvr.bin --raw extract/gamedata/CP_GM_J.BIN
python tools/hud_atlas.py extract/gamedata/CP_ASC.BIN extract/analysis/st01_hud_recheck/timer_page.png --offset 0x48000 --side 256 --flip-y --pvr extract/analysis/st01_hud_recheck/reference_pvr.bin
python tools/flycast_ram.py extract/analysis/st01_oracle_view_v1/data/vf3_28.state --image extract/exe/1ST_READ.unsc.bin --read 0x0c10b7fc:0x18
build/vf3port.exe --stage ST01 --frames 75 --capture extract/analysis/vf3_hud_st01.png
```
