# Liquid Light · 1.0.1

A real-time Windows screensaver with 90 presets. Follow two dyes as they curl into one another, watch pearl flakes drift across a marbled surface, or catch an oil bead opening into the paint below.

[**Published Windows releases**](https://github.com/LynxTWO/LiquidLight/releases) · [Browse all 90 presets](docs/presets.md) · [Measurements](docs/testing.md)

[![Preset 59, Collision. Turquoise, magenta and violet ink curl together over black.](docs/images/collision.jpg)](docs/presets.md)

*59 · Collision, rendered in SDR at 43∶18.*

## Updated in 1.0.1

| [![03 Citron bloom](docs/images/03.jpg)](docs/images/03.jpg) | [![46 Gossamer](docs/images/46.jpg)](docs/images/46.jpg) | [![50 Ember stream](docs/images/50.jpg)](docs/images/50.jpg) |
|:--|:--|:--|
| **03 · Citron bloom**<br>Finer highlights drift across the pigment as the bloom slows. | **46 · Gossamer**<br>A curl tips forward, rolls under itself and draws the surrounding smoke along. | **50 · Ember stream**<br>Gleaming particles at different depths drift through moving bands of light. |

## Install

Use 64-bit Windows 10 or 11 and a hardware Direct3D 11 driver with feature level 11_0. The ZIP is about 520 MB. The screensaver runs offline from a single `.scr` file.

1. Extract the **Windows x64 ZIP** into a folder you plan to keep. The screensaver is unsigned. Verify the ZIP against the `SHA256SUMS.txt` supplied with the same version.
2. Open **Preset guide.html** to browse the collection offline. Right-click **LiquidLight.scr** and choose **Configure** to preview a look and save settings. Windows 11 may put this under **Show more options**.
3. Right-click **LiquidLight.scr** and choose **Install**. Check the selection in Windows Screen Saver Settings, set a wait time shorter than the display sleep timer and choose **Apply**.

Move the pointer or press a key to exit. To remove the saver, switch to **None** or a different saver in Windows before deleting the extracted files. Preferences are stored under `HKEY_CURRENT_USER\Software\LiquidLight`.

## Try these first

Choose **Selected only** to stay on one preset. Timing below assumes a fresh start at normal speed.

| [![35 Lagoon coral](docs/images/35.jpg)](docs/images/35.jpg) | [![45 Silver bank](docs/images/45.jpg)](docs/images/45.jpg) | [![75 Kingfisher](docs/images/75.jpg)](docs/images/75.jpg) |
|:--|:--|:--|
| **35 · Lagoon coral**<br>Watch the little cyan bead open around 5½ seconds. Follow the flakes as the color spreads. | **45 · Silver bank**<br>Give it 20 seconds. Trace the dark curl above the white bank as the light changes inside it. | **75 · Kingfisher**<br>Follow a fine barb away from the spine. Try **Scale** to inspect how the branches join. |

**Source order** walks through the list. **Shuffle** mixes it up. Each preset remembers its own speed, scale, turbulence or drop density, saturation and rotation. Frame limit, playback, interval and HDR controls apply to the whole collection.

## Display settings

- **Display refresh** is the default. It follows the desktop refresh rate while the GPU can keep up. The saver keeps the existing desktop resolution and adapts its framing to each screen.
- **60 fps Deep** doubles the ink samples along each ray, extends shadow sampling and adds finer surface shading. Select it manually. The other frame limits are 120 and 30 fps.
- **Auto HDR** uses floating-point scRGB on a Windows HDR output and SDR elsewhere. HDR white defaults to 160 nits. The settings preview is SDR at up to 30 fps.

On a 3440 × 1440, 200 Hz Sansui HDR display with an RTX 3060, each of the three revised presets averaged 200.005 presentation calls per second. GPU load, transitions, additional displays and resolution affect timing. Tests at 8K were offscreen. See the [measurements and limits](docs/testing.md) before choosing a profile.

## Build from source

Install the Visual Studio C++ x64 tools and a Windows SDK with `fxc.exe` and `rc.exe`. In a terminal at the repository root, run the following command.

```powershell
.\build.cmd
```

The build produces `LiquidLight.scr`. C++17, HLSL and the artwork needed to build the saver are included. The renderer uses spatial fields derived from 4K footage and generates movement on the GPU. The original movie, extracted reference frames and private preparation files are excluded. The optional 4½-minute tour is a separate render from the program.

[How the renderer works](docs/rendering.md) · [Export a still](docs/rendering.md#render-a-still) · [Build the diagnostic tools](docs/testing.md#repeat-the-tests)
