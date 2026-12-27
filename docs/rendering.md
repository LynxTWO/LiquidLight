# How Liquid Light renders a preset

[Home](../README.md) · [Preset pictures](presets.md) · [Test results](testing.md)

The Windows program builds a scene from material measurements, then advances it on the GPU. The art was prepared from a 3840 × 2160 SDR recording. Pigment boundaries, silhouettes and fine details can be recognizable in the supplied data. Each preset has spatial fields with no sequence of video frames. No media player, decoder or external asset loader runs in the screensaver.

## What is in the build

[Preset definitions](../src/presets.h) connect each number to a family, timing, palette and response. [The resource table](../src/fields.rc) assigns 197 data resources. The table below uses the displayed, one-based preset number `N`.

| Resource | Representation | Purpose |
|---|---|---|
| `1000 + N` | 3840 × 2160, one 8-bit channel | Ink extinction or paint relief. Fine optical detail lives here. |
| `2000 + N` | 1024 × 576 for volumes, 1920 × 1080 for surfaces, four 8-bit channels | Pigment and material response |
| `3000 + N` for 14 oil presets | Arrays of 256 × 256 four-channel slices | Dye on raised caps and rims, indexed through [cap-index.h](../src/cap-index.h) |
| `103` | [ink-flow.bin](../src/ink-flow.bin), 256 × 144, two four-channel fields per volume | Initial guidance and sustained transport |
| `106` | [paint-grain.bin](../src/paint-grain.bin), 384 × 216, four channels | Directional detail and current coefficients. The specialized contact and ember fits use a 192 × 108 subregion. |
| `107` | [surface.bin](../src/surface.bin), 16 bytes per seed | 1,076,109 pearl particle records across the collection |

The [194 material packets](../src/materials) store byte differences from the row above, compressed losslessly with Windows XPRESS Huffman. [MaterialBank](../src/materials.h) decompresses each packet to its known size, then adds back the previous row modulo 256. It builds five mip levels for extinction, relief and color. Drop atlases have one level. The program keeps two active sets for transitions and can prepare the next one on a worker thread. The transport fields and seed records stay resident.

For example, preset 59 uses [59-ink-depth.llf](../src/materials/59-ink-depth.llf) and [59-ink-pigment.llf](../src/materials/59-ink-pigment.llf). These fields have different dimensions and meanings. Resampling a packet as an ordinary color picture would break its contract with the shader. Changing an input resolution requires updating the field preparation, pitches, loader, filtering and tests together.

The source tree includes the finished measurements. Some generated headers name the offline scripts that prepared them. Those scripts, the source recording and the original reference images are outside this repository. The normal build needs none of them.

## Changes in 1.0.1

The renderer selects specialized pixel shaders for three presets and dedicated momentum and transport kernels for Gossamer. The other 87 use the standard paths. Each profile still renders at the selected output size.

- **03 · Citron bloom** uses a measured pigment current followed by weaker circulation. The surface pass moves the centers of the pearl glints independently and reduces their diameter to 77.2% of the previous value. A gentler relief response keeps the finer grains visible in the yellow paint.
- **46 · Gossamer** uses a local flow field, density and entrainment to guide the leading curl. [Its cross section](../src/gossamer.hlsli) constrains both the rolling sheet in the volume and the fine highlight where a ray grazes its edge. The measured guidance is strongest during the first seconds. The simulation continues as it weakens. On wide displays the camera follows the descending fold and then returns.
- **50 · Ember stream** uses a measured, varying horizontal speed. [The particle pass](../src/embers.hlsli) carries separate glints through a rolling current with depth-dependent drift. The material shader traces the inverse of the same shears, keeping the bands of light aligned with the stream.

The original 4K field dimensions are unchanged. Only the transport entries for Citron bloom and Gossamer changed in the two binary coefficient banks. The individual material packets and the pearl seed bank are unchanged.

## Ink and smoke

The 37 volumes maintain velocity, density, displacement and dye between frames. [The fluid driver](../src/fluid.h) advances a 96 × 56 × 28 velocity grid, computes divergence, solves for pressure and projects the velocity. [Compute shaders](../src/smoke.hlsl) transport material through a 224 × 128 × 56 volume and estimate incident light along a second path. A ray integration produces light, opacity and material coordinates. [The final shader](../src/volume.hlsli) uses those coordinates to recover fine structure at display resolution.

| Setting | Pressure iterations | Ray samples | Integrated ray grid |
|---|---:|---:|---:|
| Display refresh, 120 or 30 fps | 6 | 28 | 448 × 256 |
| 60 fps Deep | 12 | 56 | 896 × 512 |

The 4K measurement is a two-dimensional optical field. Depth, lighting and the later path of the plume are estimates. Motion can depart from the recording, particularly on longer runs. A preset change uses a 1.8-second dissolve between independent states. To study one evolving volume without that transition, use **Selected only**.

Two useful technical references were [Pavel Dobryakov’s fluid simulation](https://github.com/PavelDoGreat/WebGL-Fluid-Simulation/blob/master/script.js) for curl confinement and [Sebastian Lague’s cloud shader](https://github.com/SebLague/Clouds/blob/master/Assets/Scripts/Clouds/Shaders/Clouds.shader) for light extinction. This renderer implements its own C++ and HLSL passes.

## Paint, oil and pearl

The other 53 looks are surfaces. [Paint shading](../src/paint.hlsli) follows the grain of a feather or vein as it bends. [Pearl particles](../src/surface.hlsli) move their centers along the current and shade a separate footprint for each flake. This allows a point of reflected light to keep its shape when the pigment stretches.

[Droplet geometry and shading](../src/drops.hlsli) combine convex caps, refraction, a contact rim, a light reflection and a shadow on the receiving paint. [The contact solver](../src/contact.h) separates neighboring caps. [Release events](../src/releases.hlsli) open selected films, spread dye into the liquid below and carry some flakes away from the rim. Their timing is specific to the preset.

## Framing and output

The [camera](../src/composition.h) uses the same spatial units on both axes and adjusts framing for wide displays. An unusual crop can omit part of a plume or reveal repeating surface motifs. **Scale** and **Rotation** change framing. The desktop resolution and refresh setting stay in place. Multiple screens add rendering work.

Auto HDR selects a 16-bit floating-point scRGB swap chain on an HDR output reported by Windows. SDR uses an 8-bit BGRA surface. In scRGB, 1.0 represents 80 nominal nits. Reference white can be set from 80 to 320 nits. Highlights roll off toward the reported display peak. The HDR lighting is an artistic interpretation of an SDR reference.

## Render a still

Build the saver or use `--saver` to select the extracted executable. The helper uses Python 3.10 or newer with Pillow. These commands produce new SDR PNGs. Choose an unused output path.

```powershell
python -m pip install Pillow
python tools\render_still.py 75 Kingfisher.png
python tools\render_still.py 35 Lagoon.png --size 3440x1440 --seconds 5.6
python tools\render_still.py 59 Collision.png --size 7680x4320 --deep --seconds 3
```

The helper advances all simulation steps from a fresh start and reads back only the last image. It uses 200 steps per second, or 60 with `--deep`. An 8K render has 7680 × 4320 output pixels. Its source fields keep the dimensions above.

## Generate the release files

Run these from the repository root with the built saver. Preview generation uses Pillow. The separate, silent tour also uses FFmpeg with libx264 or `--encoder h264_nvenc`. The packager itself uses the Python standard library and the included previews. It checks each ZIP entry against its input.

```powershell
python packaging\previews.py
New-Item -ItemType Directory -Path dist
python packaging\tour.py dist\LiquidLight-1.0.1-preset-tour.mp4
python packaging\package.py dist --tour dist\LiquidLight-1.0.1-preset-tour.mp4
```

To package just the Windows download, run `python packaging\package.py dist` with a fresh destination. The tour never goes in the Windows ZIP.
