// Fixed-step volume test. Only transfer the requested frames to the CPU,
// maintaining every intermediate velocity, pressure and pigment update.
#include "../src/engine.h"
#include <fcntl.h>
#include <io.h>
int main(int argc, char **argv) {
    if (argc < 4)
        return 1;
    try {
        int hz = atoi(argv[1]), length = atoi(argv[2]);
        if ((hz != 60 && hz != 200) || length < 1 || length > 600)
            return 2;
        _setmode(_fileno(stdout), _O_BINARY);
        GPU g;
        Config cfg;
        cfg.cap = hz == 60 ? 2 : 0;
        Target target(g, nullptr, 516, 216);
        for (int a = 3; a < argc; a++) {
            int i = atoi(argv[a]) - 1;
            if (i < 0 || i >= countLooks || sliceForLook[i] < 0)
                return 3;
            int sample = 0;
            for (int j = 0; j <= hz * length; ++j) {
                target.draw(i, 1.8 + double(j) / hz, cfg);
                if (j == (sample * hz + 3) / 6) {
                    target.save(stdout);
                    if (ferror(stdout))
                        return 4;
                    ++sample;
                }
            }
            if (sample != length * 6 + 1)
                return 5;
        }
        return 0;
    } catch (...) {
        return 6;
    }
}
