# Liquid Light 1.0.0 measurements

[Home](../README.md) · [All 540 single-preset measurements](preset-times.md) · [Renderer](rendering.md)

Tests used one GeForce RTX 3060 with 12 GB of VRAM, Windows 11 and a Sansui 3440 × 1440 HDR display set to 200 Hz. The 200 fps budget is **5.00 ms** per frame. The 60 fps budget is **16.67 ms**. These are measurements on one system. Driver behavior, other applications, clocks and multiple outputs can all change the result.

## What reached the display

The real full-screen presentation loop ran for 28 seconds per profile across eight preset changes, with Auto HDR active. Logging excluded the first 0.6 seconds. The rate below is the reciprocal of the mean interval between presentation calls. The last column uses the change in the DXGI displayed-frame counter between consecutive valid readings.

| Profile | Mean calls/s | Logged intervals | Displayed-frame increments of one |
|:--|--:|--:|--:|
| Display refresh | 200.005 | 5,480 | 5,478 of 5,478 |
| 60 fps Deep | 60.001 | 1,643 | 1,641 of 1,641 |

In the first run the refresh counter also advanced once in every valid interval. In Deep the panel remained at 200 Hz, usually holding each frame for three or four refreshes. The counters describe Windows presentation. Physical scanout, luminance and panel color were not measured with instruments.

## GPU time and transitions

The single-preset column shows the largest **mean** among 90 presets in an offscreen SDR target. Each run warmed up for four frames, then measured 32 frames, or six at 8K. A separate HDR test rendered 100 crossfade windows and 30 oil-event windows at each resolution. Each window measured 48 frames after six warm-up frames. Times exclude presentation.

| Output | Profile | Slowest preset | Slowest HDR transition | Transitions over budget | Slowest HDR oil event |
|:--|:--|--:|--:|--:|--:|
| 3440 × 1440 | Standard, 200 target | 1.883 ms | 3.285 ms | 0 / 100 | 1.795 ms |
| 3440 × 1440 | Deep, 60 target | 3.368 ms | 6.200 ms | 0 / 100 | 2.288 ms |
| 3840 × 2160 | Standard, 200 target | 2.827 ms | 5.310 ms | 2 / 100 | 2.935 ms |
| 3840 × 2160 | Deep, 60 target | 3.700 ms | 7.085 ms | 0 / 100 | 3.573 ms |
| 7680 × 4320 | Standard, 200 target | 11.529 ms | 20.570 ms | 100 / 100 | 11.460 ms |
| 7680 × 4320 | Deep, 60 target | 13.765 ms | 29.685 ms | 57 / 100 | 13.894 ms |

At 8K, 44 of the 90 standard preset means exceeded 5 ms. All individual Deep means fit in 16.67 ms. Six standard transitions also exceeded 16.67 ms. On this GPU, **Selected only** avoids drawing two scenes during a dissolve. 4K and 8K tests were offscreen. Only 3440 × 1440 had a display test.

### Individual frames at 3440 × 1440

A separate FP16 test collected timestamp pairs for 157 seconds of simulated time per profile, including complete transitions and oil releases. The table shows a run with other GPU work kept idle.

| Profile | Frames | Median | 99th percentile | Maximum | GPU frames over budget |
|:--|--:|--:|--:|--:|--:|
| Standard | 31,400 | 1.455 ms | 3.319 ms | 3.972 ms | 0 |
| Deep | 9,420 | 1.976 ms | 6.091 ms | 7.035 ms | 0 |

An earlier run with concurrent browser work recorded **16 of 31,400** standard GPU frames above 5 ms, peaking at 6.475 ms. The idle run also had one 9.86 ms CPU submission in the offscreen test, which submits batches of up to 60 frames. GPU timestamps alone cannot establish uninterrupted presentation. Use the full-screen check for that.

## Image and motion checks

- All 197 embedded data resources matched their source files. A clean checkout with the same compiler, SDK and build settings reproduced the packaged executable byte for byte.
- All 90 presets were checked at nine resolutions in SDR and HDR with both profiles. The 3,240 images covered 59,859,605,160 pixels. None had an invalid channel or failed the nonblank test. Sizes included 1919 × 1079, 3440 × 1440, 5120 × 1440, 7680 × 960, 960 × 7680 and both orientations of 7680 × 4320 and 8192 × 4320. This tests raster output and numeric range. Framing still needs visual judgment.
- A separate HDR readback checked 139 frames per profile at 3440 × 1440. Peak channel values were 888.125 and 888.750 nominal nits under a 1,000-nit ceiling. No invalid channel or sample above the ceiling was found.
- The contact test covered all 14 oil presets at default density in both profiles. No tested pair exceeded half a pixel of residual overlap after solving.
- Each of the 37 volumes ran continuously for 36 seconds at both integration rates. The test retained every simulation update and sampled six images per second at 516 × 216. All 2,664 one-second windows had nonzero motion. These small samples test continuity, with visual review needed to judge the folds.

## Repeat the tests

Use a Windows terminal at the repository root. Allow about 5 GB for the compiled diagnostics and normal build outputs. Each executable links the same material bank. Use a fresh output filename for every run. CSV output paths may be overwritten.

```powershell
.\build.cmd
python tests\check_assets.py
.\tests\build.cmd
.\obj\frame_tail.exe obj\frames200.csv 200
.\obj\frame_tail.exe obj\frames60.csv 60
.\obj\transition_test.exe obj\changes200.csv standard 3440 1440
.\obj\transition_test.exe obj\changes60.csv deep 3440 1440
.\obj\hdr_probe.exe obj\hdr.csv
.\obj\hdr_probe.exe obj\hdr-deep.csv deep
.\obj\contacts.exe obj\contacts200.csv 200
.\obj\contacts.exe obj\contacts60.csv 60
.\obj\size_matrix.exe
```

`size_matrix.exe` writes `obj\resolution.csv`. `run_volume.exe 200 36 45` writes 217 raw BGRA frames for Silver bank to standard output. Use a binary pipe for this stream. The resource checker uses standard Python 3.10 or newer.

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
