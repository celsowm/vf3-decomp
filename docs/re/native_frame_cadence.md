# Standalone vf3port frame cadence

Measured on Windows with a Ryzen 5 4500 and RTX 3060. The installed
`build/vf3port.exe` came from a Ninja build with an empty `CMAKE_BUILD_TYPE`.
The rasterizer's compile rule had no `-O` flag. Its own camera trace showed
60.04 FPS in ST01, 9.55 FPS in ST0C, and 7.82 FPS in the 3D title sequence.

Two separate builds of the same instrumented sources used the same archive
and SDL drivers. Release used GCC `-O3 -DNDEBUG`. The fight runs covered 600
simulation ticks each. The title run covered 1100, after skipping the startup
logo with `--frames`.

| Build and scene | FPS | Frame interval p95 | Draw median | Stage median | SDL present median |
| --- | ---: | ---: | ---: | ---: | ---: |
| Default ST01 | 60.03 | 17.90 ms | 14.29 ms | 0.18 ms | 0.92 ms |
| Release ST01 | 60.03 | 17.85 ms | 7.20 ms | 0.12 ms | 0.95 ms |
| Default ST0C | 9.89 | 109.08 ms | 101.98 ms | 87.88 ms | 0.82 ms |
| Release ST0C | 22.40 | 48.92 ms | 44.42 ms | 37.35 ms | 0.83 ms |
| Default title | 7.93 | 184.61 ms | 108.73 ms | 69.05 ms | 1.01 ms |
| Release title | 16.28 | 89.11 ms | 52.70 ms | 34.48 ms | 0.98 ms |

The fixed clock still advanced at about 60 ticks/s. When a draw took several
tick intervals, the next loop advanced several ticks before presenting again.
The default ST0C run advanced 501 ticks without a corresponding presentation.
At 60 FPS the whole loop has 16.67 ms. In Release, ST0C still spends over
twice that budget in stage drawing alone.

ST0C and the opening share the software rasterizer. `stage_view.c` sends their
triangles into `vf3_view_raster_triangle`, which walks the 960×540 target on the
CPU, testing depth and evaluating perspective-correct texture coordinates and
bilinear filtering. The rasterizer flush draws queued translucent triangles,
then uploads the resulting buffer as an SDL texture for composition. ST01's
stage uses SDL geometry while its fighters still use the CPU rasterizer.
The opening advances its authored 3D state every three NTSC fields, per
`vf3_title_pair_time`. That cadence is separate from SDL presentation.

In a second Release ST0C run (900 ticks), SDL reported `direct3d11`, VSync 0,
and a 74.970 Hz display mode. Four Windows GPU engine counter samples for
the port's PID showed 2–3% utilization on the 3D engine while the port ran at
23.44 FPS. The stage took 36.02 ms and SDL present took 0.98 ms in the median.
The Windows samples come from
`Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine`
filtered to `Name -like "pid_<PID>_*engtype_3D"` during the run.

Run these from the repository root. An existing archive and its title sidecars
can be shared across builds. Use `-DCMAKE_BUILD_TYPE=Release` in a separate
build directory for the optimized comparison.

```powershell
python tools/native_stage_smoke.py --live --exe build/framerate-release/vf3port.exe --archive build/vf3_assets.vfa --frames 600 --camera-traces extract/analysis/framerate-release ST01 ST0C
python tools/native_stage_smoke.py --live --title --exe build/framerate-release/vf3port.exe --archive build/vf3_assets.vfa --frames 1100 --camera-traces extract/analysis/framerate-release-intro ST01
python tools/native_stage_smoke.py --summarize-camera extract/analysis/framerate-release/ST0C.csv
```

`present_ms` timestamps the return from `SDL_RenderPresent`. `stage_ms` covers
environment and arena draw calls and is part of `draw_ms`. The later queue
flush and texture upload are also in `draw_ms`. `update_ms` includes simulation
and audio pump work. These intervals describe the application's frame delivery
to SDL. Physical scanout timing would require a display-side trace.

## Direct3D 11 compute rasterizer

`vf3port` uses compute rasterization when SDL supplies a feature-level 11
Direct3D 11 device and the shader and resources initialize. Other renderers
can use the CPU path. Set `VF3_CPU_RASTER=1` for an explicit CPU comparison.
`VF3_RASTER_DUMP` also selects the CPU path so its depth and shadow dumps
remain available.

The native stage and fighter code still projects vertices and submits the same
triangles and texture data. The host bins the commands into 16×16 pixel tiles,
preserving submission order. Each compute thread evaluates one pixel's
depth, perspective interpolation, PVR filter weights, table fog, shadow
commands and alpha blending. The result stays on the D3D11 device for SDL
composition. The first GPU presentation completes before the simulation
clock starts, so first-use shader compilation and texture uploads cannot
consume simulation ticks.

On the same machine, the rebuilt default `build/vf3port.exe` measured:

| Scene | FPS | Frame interval p95 | Ticks without a presentation |
| --- | ---: | ---: | ---: |
| ST01, 600 ticks | 59.98 | 17.43 ms | 0 |
| ST0C, 600 ticks | 59.97 | 17.76 ms | 0 |
| Title, first 1100 ticks | 59.98 | 17.95 ms | 0 |
| Title through the card, 13650 ticks | 60.00 | 18.17 ms | 0 |

The ST0C host draw time fell from 101.98 to 3.56 ms in the median. GPU draw
times in this trace describe host work and command submission. D3D11 can
execute those commands asynchronously.

```powershell
python tools/native_stage_smoke.py --live --frames 600 --camera-traces extract/analysis/raster-gpu-default ST01 ST0C
python tools/native_stage_smoke.py --live --title --frames 1100 --camera-traces extract/analysis/raster-gpu-default-title ST01
build/vf3port.exe build/vf3_assets.vfa --title --frames 13650 --camera-trace extract/analysis/raster-gpu-full-title.csv
python tools/native_stage_smoke.py --summarize-camera extract/analysis/raster-gpu-full-title.csv
python tools/native_raster_compare.py extract/analysis/raster-gpu-final
```

The raster comparison captures the same tick or title field with each backend
using the same SDL renderer. Across seven 960×540 captures the mean absolute
RGB error ranged from 0.00046 to 0.04597 levels. At most six pixels per
checkpoint differed by more than one level in any channel. One pixel at
TA 390 differed by 51 levels in its most affected channel. The comparison
checks the GPU implementation against this port's CPU implementation.
