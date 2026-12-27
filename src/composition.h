#pragma once
#include "ink-aperture.h"

// The 16:9 material uses coordinates measured in picture heights. Keep the
// same units on both axes. Move the crop, never the simulated particles.
// Values in this function refer to the numbers in the guide.
inline float easeCrop(float v) {
    float t = clamp(v, 0.f, 1.f);
    return t * t * (3 - 2 * t);
}

inline void composeWide(Constants &c) {
    constexpr float sensor = 16.f / 9, wide = 43.f / 18;
    float aspect = c.view.x / c.view.y;
    if (aspect <= sensor) return;
    float mix = easeCrop((aspect - sensor) / (wide - sensor));
    int look = int(c.medium.y);
    float extra = 1.f;
    if (c.medium.x >= 0) {
        // An inlet that reaches the side of the tank continues off screen.
        // Retain negative space around jets that end within the tank.
        switch (look) {
        case 45: case 48: case 61: case 64: case 83: case 87:
            extra = 1.402f / 1.27f; break;
        case 89:
            extra = (1.402f * 1.29f) / (1.27f * 1.13f); break;
        case 69:
            extra = 1.18f / 1.13f; break;
        case 46: case 47: case 84:
            extra = 1.393f / 1.244f; break;
        case 57: case 58: case 59: case 62: case 66: case 70: case 82: case 85: case 88:
            extra = 1.382f / 1.13f; break;
        default:
            if (c.lens.w == 13) extra = 1.393f / 1.32f;
        }
        extra = 1 + mix * (extra - 1);
        c.lens.x *= extra;
        // Account for the larger optical displacement at the long focal length.
        float gain = opticalResponse[int(c.medium.x)];
        c.material.w *= (1 + mix * (gain - 1)) / extra;
        return;
    }
    // Choose the view using the measured trajectories on either side of a
    // rupture. At 43:18 the normal paint lens already magnifies by 1.159.
    // Retain that lens in other scenes. Rotate the offset with the camera.
    float seconds = c.view.z / looks[look-1].rate;
    float y = 0.f, scale = 1.f;
    switch (look) {
    case 18: case 20: scale = 1.19f; break;
    case 32: scale = 1.039f; y = .102f; break;
    case 33: case 34: case 36: scale = 1.112f; break;
    case 37: scale = 1.075f; y = .088f; break;
    case 38: scale = 1.15f; y = .119f; break;
    case 39:
        // Follow the tall arc from the bottom bead to the amber one.
        scale = .929f;
        y = -.013f + .061f * easeCrop((seconds-1.f)/6.65f);
        y *= 1-easeCrop((seconds-8.6f)/10.4f);
        break;
    case 40: scale = 1.18f; break;
    case 41:
        // The large bottom and small top openings travel in opposite
        // parts of the frame. Ease the camera between them only once.
        scale = .961f;
        y = -.103f + .174f * easeCrop((seconds-.37f)/6.79f);
        y *= 1-easeCrop((seconds-8.f)/10.f);
        break;
    }
    c.lens.x *= 1 + mix * (scale - 1);
    c.waveInfo.w = mix * y;
}
