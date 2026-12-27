# Liquid Light 1.0.1 measurements

[Home](../README.md) · [GPU time for all 90 presets](preset-times.md) · [Renderer](rendering.md)

We tested one GeForce RTX 3060 with 12 GB of VRAM, Windows 11 and a Sansui 3440 × 1440 HDR display at 200 Hz. A frame has **5.00 ms at 200 fps** and **16.67 ms at 60 fps**. Results depend on the display, background work, drivers and GPU clocks.

## Full-screen presentation

Each updated preset ran on its own for 12 seconds after 0.6 seconds of startup. Windows reported 3440 × 1440 with HDR active. The rate is the reciprocal of the mean interval between calls to present. The remaining columns show differences between the first and last valid DXGI counters.

| Display refresh | Intervals | Mean calls/s | Displayed frames | Refreshes |
|:--|--:|--:|--:|--:|
| 03 · Citron bloom | 2,400 | 200.005 | 2,398 | 2,398 |
| 46 · Gossamer | 2,400 | 200.005 | 2,398 | 2,398 |
| 50 · Ember stream | 2,400 | 200.005 | 2,398 | 2,398 |

The first sample in each log had no valid display counters. The next 2,399 samples gave 2,398 differences. In Citron bloom both counters advanced by two and then zero on adjacent reads. All remaining increments were one. Submissions advanced once per interval. The logs describe Windows presentation. They cannot establish physical scanout, brightness or panel color. The final executable differs from the timed one only in its version information and reproducible build identifier. Its code, shaders and data match byte for byte.

## GPU time at 3440 × 1440

The separate FP16 offscreen test used GPU timestamp pairs for every frame after warm-up. It includes nine full 1.8-second dissolves into, out of and between the three looks. Times exclude presentation and CPU submission. No measured GPU frame exceeded its profile budget.

| Scene | 200 mode frames | 99th percentile | Max | Deep frames | 99th percentile | Max |
|:--|--:|--:|--:|--:|--:|--:|
| 03 · Citron bloom | 2,300 | 1.226 ms | 1.370 ms | 690 | 1.577 ms | 1.683 ms |
| 46 · Gossamer | 3,420 | 2.001 ms | 2.147 ms | 1,026 | 3.218 ms | 3.423 ms |
| 50 · Ember stream | 2,700 | 1.399 ms | 1.627 ms | 810 | 1.392 ms | 1.458 ms |
| Nine transitions | 3,240 | 3.444 ms | 3.757 ms | 972 | 5.154 ms | 5.610 ms |

A broader HDR test measured 100 transitions and 30 oil events per profile. The slowest 48-frame means were 3.153 ms and 1.709 ms at 200, then 6.015 ms and 2.086 ms in Deep. An earlier version recorded occasional overruns during concurrent browser use. A fast mean does not rule out stutter under load.

## Resolution and color

The [per-preset table](preset-times.md) contains 540 offscreen SDR means. Each case warmed up for four frames before timing 32 frames, or six at 8K.

| Offscreen size | Slowest of 90 standard means | Above 5 ms | Slowest of 90 Deep means | Above 16.67 ms |
|:--|--:|--:|--:|--:|
| 3440 × 1440 | 1.630 ms | 0 | 3.260 ms | 0 |
| 3840 × 2160 | 2.775 ms | 0 | 3.640 ms | 0 |
| 7680 × 4320 | 11.047 ms | 42 | 13.064 ms | 0 |

At 8K on this GPU, use **60 fps Deep** and **Selected only** to avoid drawing two scenes during a dissolve. The 8K checks were offscreen. Only the 3440 × 1440 screen received a presentation test.

- All 3,240 render checks passed across 90 presets, SDR and HDR, both quality settings and nine sizes. They covered 59,859,605,160 pixels, including portrait, 1919 × 1079, 7680 × 960 and both orientations of 8192 × 4320. These tests check range and nonblank output. Framing needs visual review.
- At 3440 × 1440, 139 HDR frames per profile had no invalid channels or samples above the 1,000-nit ceiling. The largest channel values were 935.625 and 936.250 nominal nits.
- All 14 oil presets passed the contact tests at default density in both profiles. No tested pair retained more than half a pixel of overlap.

## Image and motion

The source comparison used the same decoded SDR frame for each preset and the same 3840 × 2160 framing. The error measures fine texture. At widths of 3,840, 1,920 and 960 pixels, take the absolute grayscale residual from a Gaussian blur with sigma 1.25. For the mean and RMS at each scale, compute the absolute natural logarithm of the render-to-reference ratio after adding 0.05 to both values. Average the six results. Lower is closer. The score cannot assess where the detail sits or how it moves.

| Preset | 1.0.0 error | 1.0.1 error | Reduction |
|:--|--:|--:|--:|
| 03 · Citron bloom | 0.092889 | 0.013090 | 85.9% |
| 46 · Gossamer | 0.067614 | 0.029156 | 56.9% |
| 50 · Ember stream | 0.058452 | 0.015492 | 73.5% |

A separate low-resolution color comparison and motion tracking improved on the opening sections of all three. These are reference fits. Later motion can diverge. Gossamer ran for 90 simulated seconds per profile at 516 × 216 with every solver step retained. All 180 one-second windows showed motion at six samples per second. This checks continuity and cannot establish visual fidelity by itself.

The other 87 presets matched the 1.0.0 starting images pixel for pixel at 4K in each profile. The 194 material packets and the pearl seed bank were unchanged. Only the Citron bloom and Gossamer slices changed in the two coefficient banks. All 197 embedded resources matched their source files.

## Repeat the tests

Use a Windows terminal at the repository root. Allow about 5 GB for the compiled diagnostics and normal build outputs. Each executable links the same material bank. Use a fresh output filename for every run. CSV output paths may be overwritten.

```powershell
.\build.cmd
python tests\check_assets.py
.\tests\build.cmd
.\obj\frame_tail.exe obj\frames200.csv 200 focus
.\obj\frame_tail.exe obj\frames60.csv 60 focus
.\obj\transition_test.exe obj\changes200.csv standard 3440 1440
.\obj\transition_test.exe obj\changes60.csv deep 3440 1440
.\obj\hdr_probe.exe obj\hdr.csv
.\obj\hdr_probe.exe obj\hdr-deep.csv deep
.\obj\contacts.exe obj\contacts200.csv 200
.\obj\contacts.exe obj\contacts60.csv 60
.\obj\size_matrix.exe
```

For the wider 157-second timing sequence, omit `focus`. `size_matrix.exe` writes `obj\resolution.csv`. `run_volume.exe 200 36 45` writes 217 raw BGRA frames for Silver bank to standard output. Use a binary pipe for this stream. The resource checker uses standard Python 3.10 or newer.

For a single-preset sweep, run the following in Python. Add `"deep"` as the last argument to select Deep. Row one records display metadata. The offscreen benchmark always uses an SDR target. Each row after the column headings contains a preset mean. Discard a run with a disjoint GPU clock, reported as a negative time.

```python
import subprocess
subprocess.run([r".\LiquidLight.scr", "/bench", "3440", "1440", r"obj\bench.csv"], check=True)
```

The optional `/livecheck` command takes over the screen for about 28 seconds. Run it only when ready. Escape cancels the test. It uses default test settings and leaves saved preferences untouched.

```python
import subprocess
subprocess.run([r".\LiquidLight.scr", "/livecheck", r"obj\display.csv"], check=True)
subprocess.run([r".\LiquidLight.scr", "/livecheck", r"obj\display-deep.csv", "deep"], check=True)
```

For a 12-second full-screen check of a single preset, append its displayed number from 1 to 90 after the profile. This example measures Gossamer in Display refresh mode. Use `"deep"` for the Deep profile.

```python
import subprocess
subprocess.run([r".\LiquidLight.scr", "/livecheck", r"obj\gossamer.csv", "standard", "46"], check=True)
```

The source footage and the comparison clips are private inputs. The build and timing checks above can be run entirely offline with the included fields and local build tools.
