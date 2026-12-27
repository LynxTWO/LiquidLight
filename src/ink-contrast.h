// Fine density and relative dye response measured at several image scales.
// Values modulate contrast only. They never change time or camera motion.
constexpr float opticalContrast[layers][2] = {
    {1.08800f, 0.82874f}, // 44  Cold front
    {1.03443f, 0.50601f}, // 45  Silver bank
    {1.03522f, 0.46506f}, // 48  Furnace
    {1.08098f, 0.52629f}, // 51  Blush
    {1.02408f, 0.21610f}, // 52  Marigold
    {1.03640f, 0.45199f}, // 53  Verdigris
    {1.07597f, 0.53168f}, // 54  Nectar
    {1.08271f, 0.55049f}, // 55  Wisteria
    {1.08800f, 1.00000f}, // 56  Ultraviolet
    {1.04002f, 0.57965f}, // 57  Blue injection
    {1.03704f, 0.40835f}, // 58  Twin dyes
    {1.04813f, 0.51515f}, // 59  Collision
    {1.08800f, 0.78752f}, // 60  Hydrangea
    {1.08800f, 0.93244f}, // 61  Bioluminescence
    {1.08186f, 0.92451f}, // 62  Downpour
    {1.08800f, 0.63503f}, // 63  Porcelain
    {1.07593f, 0.68730f}, // 64  Lilac bank
    {1.06284f, 0.68689f}, // 65  Flare
    {1.02637f, 0.34989f}, // 66  Sunset
    {1.04466f, 0.56709f}, // 67  Fuchsia
    {1.08800f, 1.00000f}, // 68  Plum fire
    {0.94105f, 0.04500f}, // 69  Fountain
    {0.93633f, 0.04500f}, // 70  Tropical
    {1.07178f, 0.75500f}, // 71  Viridian
    {1.05583f, 0.39160f}, // 72  Peony
    {0.99907f, 0.11438f}, // 82  Chalk
    {0.99918f, 0.04500f}, // 83  Graphite
    {1.01654f, 0.23791f}, // 85  Spectrum
    {1.08800f, 1.00000f}, // 86  Emerald
    {1.05844f, 0.79854f}, // 87  Lime foam
    {0.95668f, 0.04500f}, // 88  Ochre
    {1.02211f, 0.34916f}, // 89  Sea glass
    {1.08800f, 0.79281f}, // 90  Last light
    {1.00000f, 0.05447f}, // 46  Gossamer
    {1.08071f, 0.90141f}, // 47  Carmine veil
    {1.04879f, 1.00000f}, // 49  Amber filament
    {1.07069f, 1.00000f}, // 84  Sepia
};
