// Sample continuous cap contacts over complete presets, before and after projection.
// Counts are pair observations. Each contact can span multiple frames.
#include "../src/engine.h"
#include "../src/contact.h"
struct Stats {
    unsigned long long count = 0, overlap = 0, major = 0;
    double worst = 0, sec = 0;
    unsigned idx = 0;
};
void stats(const CapContacts &caps, int sheet, double t, Stats &s) {
    for (const auto &p : caps.pairs[sheet]) {
        const auto &a = caps.records[p.i], &b = caps.records[p.j];
        float r = caps.radius[p.i], q = caps.radius[p.j];
        if (r < .995f * a[2] || q < .995f * b[2])
            continue;
        float dx = a[0] - b[0], dy = a[1] - b[1], rs = r + q;
        ++s.count;
        float d2 = dx * dx + dy * dy;
        if (d2 >= rs * rs)
            continue;
        double px = (rs - sqrtf(d2)) * 2160;
        s.overlap += px > 0.5;
        s.major += px > .10 * 2160 * min(q, r);
        if (px > s.worst) {
            s.worst = px;
            s.sec = t;
            s.idx = p.i;
        }
    }
}
int main(int argc, char **argv) {
    if (argc < 2)
        return 1;
    int fps = argc > 2 ? atoi(argv[2]) : 200, detail = argc > 3 ? atoi(argv[3]) : 100;
    vector<unsigned char> grain(paintLayers * 384 * 216 * 4);
    FILE *f = nullptr;
    if (fopen_s(&f, "src/paint-grain.bin", "rb"))
        return 2;
    if (fread(grain.data(), 1, grain.size(), f) != grain.size())
        return 3;
    fclose(f);
    CapContacts caps;
    caps.initialize(grain.data());
    if (fopen_s(&f, argv[1], "w"))
        return 4;
    fprintf(f, "id,fps,detail,steps,pair evaluations,before half px,after half px,before tenth "
               "radius,after tenth radius,worst before px,worst after px,peak center step at "
               "2160,when,cap,after worst second,after worst cap,mean solve us\n");
    auto prev = caps.records;
    int bad = 0;
    for (int id = 0; id < countLooks; ++id) {
        const auto &look = looks[id];
        if (look.family != 9)
            continue;
        int sheet = paintIndex[id];
        const auto &range = dropRange[sheet];
        Constants c{};
        c.lens.z = look.detail * detail * .01f;
        c.medium = {-1, float(id + 1), float(sheet), 0};
        Stats a, b;
        double largest = 0, when = 0, duration = 0;
        unsigned cap = 0;
        int n = int(ceilf((look.duration + 1.8f) * fps));
        for (int j = 0; j < n; ++j) {
            double t = double(j) / fps;
            c.view.z = float((t - 1.8) * look.rate);
            c.medium.w = float(t);
            c.current = paintCamera(id, c.view.z);
            double start = now();
            caps.pose(c);
            duration += now() - start;
            stats(caps, sheet, t, a);
            start = now();
            caps.resolve(sheet);
            duration += now() - start;
            stats(caps, sheet, t, b);
            for (unsigned i = range[0]; i < range[0] + range[1]; ++i) {
                if (!caps.radius[i])
                    continue;
                const auto &z = caps.records[i];
                float dx = z[0] - prev[i][0], dy = z[1] - prev[i][1];
                double distance = 2160 * sqrtf(dx * dx + dy * dy);
                if (j && distance > largest) {
                    largest = distance;
                    when = t;
                    cap = i;
                }
                prev[i] = z;
                // Verify that the static candidate list never misses a possible
                // collision. Brute force on every half-second and the first frame.
                if (j % (fps / 2) == 0) {
                    for (unsigned k = range[0]; k < i; ++k) {
                        float r = caps.radius[k] + caps.radius[i];
                        if (caps.radius[k] == 0)
                            continue;
                        float x = z[0] - caps.records[k][0], y = z[1] - caps.records[k][1];
                        if (x * x + y * y < r * r) {
                            bool found = false;
                            for (auto p : caps.pairs[sheet])
                                if (p.i == i && p.j == k) {
                                    found = true;
                                    break;
                                }
                            if (!found)
                                ++bad;
                        }
                    }
                }
            }
        }
        fprintf(f, "%d,%d,%d,%d,%llu,%llu,%llu,%llu,%llu,%.6f,%.6f,%.6f,%.6f,%u,%.6f,%u,%.4f\n", id + 1,
                fps, detail, n, a.count, a.overlap, b.overlap, a.major, b.major, a.worst, b.worst,
                largest, when, cap, b.sec, b.idx, duration * 1.e6 / n);
        fflush(f);
        printf("%02d  %.2f -> %.3f px   %llu -> %llu   step %.3f @ %.3f   %.1f us\n", id + 1, a.worst,
               b.worst, a.overlap, b.overlap, largest, when, duration * 1.e6 / n);
        fflush(stdout);
    }
    fclose(f);
    printf("%d missed pairs\n", bad);
    return bad ? 5 : 0;
}
