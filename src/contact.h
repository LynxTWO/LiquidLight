#pragma once
#include "cap-bend.h"
// Resolve near contacts once per oil layer. The same instance record positions
// a droplet, its shadow, the released film and both populations of floating flakes.
// Everything is evaluated from elapsed time so frame rate and seeking do not
// change the equilibrium or leave stale positions during a preset transition.
struct CapContacts {
    using Record = array<float, 16>;
    static_assert(sizeof(Record) == sizeof(spheres[0]));
    struct Flow {
        float x, y, sinX, sinY;
    };
    struct Pair {
        unsigned i, j;
        float nx, ny, share;
    };
    vector<Record> records;
    vector<Flow> flows;
    vector<float> radius;
    struct ActiveContact {
        Pair pair;
        float minimum, total;
        unsigned index;
    };
    vector<Pair> pairs[paintLayers];
    vector<ActiveContact> nearby;
    vector<float> contactPressure;
    struct Axis { float x, y; };
    vector<Axis> directions;
    V drift[paintLayers]{};
    static float smooth(float a, float b, float x) {
        float u = clamp((x - a) / (b - a), 0.f, 1.f);
        return u * u * (3 - 2 * u);
    }
    void initialize(const unsigned char *map) {
        records.resize(size(spheres));
        flows.resize(size(spheres));
        radius.resize(size(spheres));
        memcpy(records.data(), spheres, sizeof(spheres));
        for (int id = 0; id < countLooks; ++id) {
            if (looks[id].family != 9)
                continue;
            const int sheet = paintIndex[id];
            const auto &range = dropRange[sheet];
            const unsigned end = range[0] + range[1];
            const float seed = float(id) * 3.413f + 4.17f;
            // A camera fitted to a longer move can have a different initial
            // tangent from the affine estimate used to encode the flow.
            // Convert between them once, in the units of the flake shader.
            const auto &affine = currents[sheet];
            const auto camera = paintCamera(id, .001f);
            const float scale = 1.f / looks[id].rate;
            auto &diff = drift[sheet];
            diff = {affine[0] - 1000 * camera.x, affine[1] - 1000 * camera.y,
                    affine[2] - 1000 * camera.z, affine[3] - 1000 * camera.w};
            for (unsigned i = range[0]; i < end; ++i) {
                const auto &s = spheres[i];
                // Static flow at the measured center, using the same continuation
                // and bilinear interpolation as the moving paint.
                const float u = s[0] * .5625f, v = s[1];
                const float dx = max(0.f, abs(u) - .5f), dy = max(0.f, abs(v) - .5f);
                const float x = u + min(.27f, dy) * .54f * sinf(12 * u + seed);
                const float y = v + min(.27f, dx) * .81f * cosf(8 * v + seed);
                auto mirror = [](float q) {
                    float t = .5f * q + .25f;
                    return clamp(1 - abs(2 * (t - floorf(t)) - 1), .005f, .995f);
                };
                const float fx = mirror(x + .014f * min(1.f, 15 * dx) * sinf(22 * y + seed)) * 192 - .5f;
                const float fy = mirror(y + .014f * min(1.f, 15 * dy) * sinf(22 * x + seed)) * 108 - .5f;
                const int ix = int(fx), iy = int(fy);
                auto read = [&](int c) {
                    auto row = [&](int line) {
                        const unsigned char *p = map + ((216 * sheet + line) * 384 + ix) * 4 + c;
                        return p[0] + (p[4] - p[0]) * (fx - ix);
                    };
                    float a = row(iy), b = row(iy + 1);
                    return ((a + (b - a) * (fy - iy)) * (2.f / 255) - 1) * currents[sheet][4];
                };
                flows[i] = {read(0), read(1), sinf(51 * s[3]), sinf(37 * s[3])};
                {
                    // The motion field was measured in real seconds. Rebase its
                    // residual velocities against the camera in shader time.
                    float vx = affine[0] + affine[3]*s[0] - affine[2]*s[1];
                    float vy = affine[1] + affine[3]*s[1] + affine[2]*s[0];
                    auto &flow = flows[i];
                    flow.x = scale*(flow.x+vx) - vx + diff.x + diff.w*s[0] - diff.z*s[1];
                    flow.y = scale*(flow.y+vy) - vy + diff.y + diff.w*s[1] + diff.z*s[0];
                    if (s[11] == 1 && s[2] > .05f) {
                        flow.x *= .19f;
                        flow.y *= .19f;
                    }
                }
                records[i][11] = 65536.f * s[11] + float(capLayers[i]);
                // A film stretches for a short interval between its first
                // deformation and actual rupture. Keep the pressure wave,
                // specular rim, detached flakes and stain on one clock.
                float lag = 0;
                switch (int(s[11])) {
                case 2: lag=.035f; break;
                case 3: lag=.006f; break;
                case 4: lag=.031f; break;
                case 5: lag=.022f; break;
                case 7: lag=.080f; break;
                case 8: lag=(id==37 && s[6]>.8f) ? .011f : -.009f; break;
                case 10: lag=.034f; break;
                case 11: lag=-.007f; break;
                case 12: lag=.005f; break;
                case 14: lag=.021f; break;
                case 15: lag=.011f; break;
                }
                records[i][8] = s[8] + lag;
                // Conservative broad phase for bounded drift, recoil and pressure.
                for (unsigned j = range[0]; j < i; ++j) {
                    const auto &p = spheres[j];
                    float x0 = s[0] - p[0], y0 = s[1] - p[1], r = s[2], q = p[2];
                    float reach = 2.05f * (r + q) + (id == 34 ? .119f : .032f);
                    reach += capTravel[sheet][1] * (capVelocity[i][2] + capVelocity[j][2]);
                    reach += capBend[i][4] + capBend[j][4];
                    if (id == 38 && (s[11]==9 || p[11]==9))reach+=.246f;
                    if (x0 * x0 + y0 * y0 > reach * reach)
                        continue;
                    float inv = 1.f / sqrtf(x0 * x0 + y0 * y0);
                    pairs[sheet].push_back({i, j, x0 * inv, y0 * inv, q * q / (r * r + q * q)});
                }
            }
        }
        for (const auto &list : pairs)
            nearby.reserve(list.size());
        contactPressure.resize(nearby.capacity());
        directions.resize(nearby.capacity());
    }
    void pose(Constants &c) {
        const int sheet = int(c.medium.z);
        int count = 0;
        unsigned waveOwner[8]{};
        const auto &range = dropRange[sheet];
        const float t = c.view.z, clock = c.medium.w;
        const float slip = sinf(t * .57f) / .57f;
        const auto &cam = c.current;
        const float seconds = t / looks[int(c.medium.y) - 1].rate;
        const float scale = expf(-cam.w), ca = scale * cosf(cam.z), sa = scale * sinf(cam.z);
        const auto &timing = capTravel[sheet];
        const float travel = timing[0] * sinf(seconds / timing[0]);
        const float inverseBound2 = 1.f / (timing[1] * timing[1]);
        // The turning term has zero velocity at the first measured center.
        // Saturate the time coordinate without abruptly stopping a bead,
        // then let the underlying currents carry it beyond the shot.
        float arcTime = bendTime[sheet] > 0 ? max(0.f,seconds / bendTime[sheet]) : 0;
        const float tail = 1 - smooth(1.05f,2.45f,arcTime);
        if (arcTime>.9f) arcTime=.9f+.18f*tanhf((arcTime-.9f)/.18f);
        const float bendWeight = arcTime*arcTime*tail, change = arcTime-.7f;
        for (unsigned i = range[0]; i < range[0] + range[1]; ++i) {
            auto &d = records[i];
            const auto &s = spheres[i];
            const auto &flow = flows[i];
            float r = s[2], swell = 1, pressure = 1;
            if (s[10] > c.lens.z) {
                radius[i] = 0;
                continue;
            }
            if (s[8] < 1000000.f) {
                float a = clock - d[8];
                if (a >= 0)
                    a = fmodf(a, s[9]);
                if (s[11] == 4)
                    a -= .29f * max(0.f, a - 1.7f);
                if (s[11] == 1 && r < .045f)
                    swell += .088f * smooth(-2.25f, -.18f, a) * (1 - smooth(0, .086f, a));
                // Keep the rim under pressure until the film breaks. The
                // expanding stain may pass underneath intact neighbors.
                const int kind = int(s[11]);
                float regain = kind == 0 ? smooth(5.9f,11.1f,a) : smooth(12.f,18.1f,a);
                float loss = .94f * smooth(.055f,1.28f,a);
                if (kind == 10)
                    loss = .233f*smooth(0,.29f,a)+.707f*smooth(.51f,3.9f,a);
                if (kind == 9)
                    loss = .13f*smooth(0,.21f,a) + .81f*smooth(6.4f,10.6f,a);
                if (kind == 13)
                    loss = .219f*(1-expf(-39*max(0.f,a))) + .503f*min(1.f,max(0.f,a/.584f))
                        + .218f*smooth(.584f,1.63f,a);
                pressure -= loss * (1-regain);
                // A coating thinning out across the air-liquid interface
                // pushes outwards. The inverse radial map has positive slope
                // everywhere. Both it and its derivative join the undisturbed
                // substrate continuously. Avoid adding tiny distant waves.
                if (kind && a>0 && a<11 && count<8) {
                    float front = 1-expf(-a*(kind==3 ? 6.f : 12.f));
                    float reach = r * (2.34f + 1.31f*front);
                    float f = kind==9 ? .278f : kind==10 ? .088f : kind==14 ? .23f : .44f;
                    if (kind==2) f=.31f;
                    if (kind==11) f=.35f;
                    if (kind==3) {f=.382f; reach+=.084f*smooth(.0f,1.15f,a);}
                    if (c.medium.y==35) f=.19f;
                    reach = min(.538f,reach);
                    f *= front * (1 - smooth(4.7f,11.f,a));
                    c.waves[count] = {0,0,1/(reach*reach),f};
                    waveOwner[count++] = i;
                }
            }
            radius[i] = r * swell * pressure;
            float bob = min(.003f, r * .067f);
            if (c.medium.y == 35 || c.medium.y == 37 || c.medium.y == 41)
                bob *= .06f + .94f*smooth(.24f,3.4f,abs(t));
            const auto &velocity = capVelocity[i];
            bob *= 1 - .92f * velocity[2] * (1 - smooth(2.f, 7.f, abs(seconds)));
            float x = s[0] + bob * (sinf(.57f * t + 51 * s[3]) - flow.sinX);
            float y = s[1] + bob * (sinf(.41f * t + 37 * s[3]) - flow.sinY);
            if (c.medium.y == 35) {
                float dx = s[0] + .4241f, dy = s[1] - .1406f;
                if (dx * dx + dy * dy < .041f * .041f) {
                    // Nearest bead receives the pressure impulse from each
                    // observed front. Neighboring contacts carry it upstream.
                    float follow = 1 - smooth(.012f, .041f, sqrtf(dx * dx + dy * dy));
                    float a = fmodf(clock + 42.80f - 8.07f, 42.80f);
                    float b = fmodf(clock + 43.74f - 12.392f, 43.74f);
                    float kick = (1 - expf(-4.3f * a)) * expf(-.22f * a);
                    float lift = (1 - expf(-6.7f * b)) * expf(-.39f * b);
                    x += follow * (.041f * kick + .012f * lift);
                    y -= follow * (.016f * kick + .052f * lift);
                }
                dx = s[0] + .4122f;
                dy = s[1] - .2403f;
                if (dx * dx + dy * dy < .039f * .039f) {
                    float gold = 1 - smooth(.012f, .039f, sqrtf(dx * dx + dy * dy));
                    float w = gold * smooth(1.5f, 10.1f, clock) * (1 - smooth(16.7f, 25, clock));
                    x += w * .004f;
                    y += w * .001f;
                }
            }
            float dx = slip * flow.x, dy = slip * flow.y;
            float weight = 1 / (1 + sqrtf(dx * dx + dy * dy) / (.012f + .42f * r));
            // Travel through the measured current. The camera and the bead
            // are fitted separately, so subtract the camera transform once.
            float u = s[0] + travel * velocity[0] - cam.x;
            float v = s[1] + travel * velocity[1] - cam.y;
            float rx = ca * u + sa * v - s[0];
            float ry = ca * v - sa * u - s[1];
            // Smooth fourth-order limiter retains the initial tangent and
            // puts a finite upper limit on the excursion of every cap.
            float k = (rx * rx + ry * ry) * inverseBound2;
            float projected = velocity[2] / sqrtf(sqrtf(1 + k * k));
            float ambient = weight * (1 - velocity[2]);
            d[0] = x + dx * ambient + rx * projected;
            d[1] = y + dy * ambient + ry * projected;
            if (c.medium.y==37) {
                // The widening pool lifts the detached drops at its sides.
                // The close group travels on a slower lateral current until
                // the cream opens and draws its neighbors into the wake.
                const float w=1-smooth(5.6f,13.7f,seconds);
                const float left=smooth(.42f,.69f,-s[0]);
                const float right=smooth(.25f,.53f,s[0]);
                const float lift=smooth(1.25f,6.78f,seconds);
                const float side=smooth(0,3.16f,seconds);
                const float pull=smooth(2.8f,5.71f,seconds);
                const float center=1-left-right;
                float vx=(.0059f*side+.032f*pull)*center;
                vx+=left*.054f*smooth(3.6f,5.86f,seconds);
                vx+=right*(-.021f*smooth(1.37f,3.03f,seconds)+.035f*smooth(2.89f,4.25f,seconds)
                           -.023f*smooth(4.68f,5.92f,seconds));
                float vy=-lift*(.073f*left+.119f*right);
                vy+=.0043f*center*side;
                if(s[11]==3) {
                    const float hold=1-smooth(3.01f,4.01f,seconds);
                    vx-=hold*(.007f*smooth(0,1.1f,seconds)+.0125f*side);
                    vy-=hold*.005f*side;
                }
                d[0]+=w*vx;
                d[1]+=w*vy;
            }
            if (c.medium.y==39) {
                // A second current carries the opening yellow lens rapidly up
                // the right side. Drag on its neighbors decays with distance.
                const float age = max(0.f,seconds-3.06f);
                const float shift = (1-expf(-age*.27f))*(1-smooth(6.f,18.f,age));
                float cx = s[0]-.469f, cy = s[1]-.022f;
                float entrainment = 1.f/(1+12*cx*cx+8*cy*cy);
                float carried = s[11]==9 ? 1.f : .34f*entrainment*entrainment;
                d[0] += shift*carried*.091f;
                d[1] -= shift*carried*.284f;
            }
            if (c.medium.y==41 && i==range[0]+556) {
                const float z = sinf(seconds*.212f);
                d[0]+=.038f*z;
                d[1]-=.046f*z;
            }
            if (c.medium.y==35){
                float fit = sinf(seconds*.157f);
                if (s[11]==4) {d[0]+=.0185f*fit; d[1]-=.028f*fit;}
                if (s[11]==6) d[1]+=.042f*fit;
                if (s[11]==1 && s[2]<.045f) {d[0]-=.005f*fit; d[1]-=.007f*fit;}
            }
            const auto &bend = capBend[i];
            const float ax = bend[0] + change * bend[2];
            const float ay = bend[1] + change * bend[3];
            d[0] += bendWeight * (ca*ax + sa*ay);
            d[1] += bendWeight * (ca*ay - sa*ax);
        }
        if (c.medium.y==35) {
            const auto &cap=records[range[0]+228];
            if (cap[10]<=c.lens.z) {
                const float k=expf(cam.w),a=cosf(cam.z)*k,b=sinf(cam.z)*k;
                const float elapsed=clock-cap[8];
                c.wake={cam.x+a*cap[0]-b*cap[1],cam.y+b*cap[0]+a*cap[1],
                        k*cap[2],elapsed>0 ? fmodf(elapsed,cap[9]) : elapsed};
            }
        }
        c.waveInfo.x = float(count);
        for (int k=0;k<count;k++) {
            const auto owner=waveOwner[k];
            const auto &s=spheres[owner];
            auto &wave=c.waves[k];
            wave.x=records[owner][0];
            wave.y=records[owner][1];
            if (s[11]==3) {
                float age=fmodf(clock-records[owner][8],s[9]);
                float trail=(1-expf(-1.48f*age));
                wave.x+=.092f*trail;
                wave.y+=.274f*trail;
            }
            // A small fraction of the radial momentum reaches adjacent beads.
            // A large bead is harder to accelerate than a small one.
            for(unsigned i=range[0];i<range[0]+range[1];i++){
                if(i==owner || radius[i]==0)continue;
                auto &p=records[i];
                float dx=p[0]-wave.x,dy=p[1]-wave.y;
                float q=(dx*dx+dy*dy)*wave.z;
                if(q>=1)continue;
                float weight= min(1.f,s[2]/spheres[i][2]);
                float gain= c.medium.y==35 ? .05f : s[11]==3 ? .16f : .64f;
                float impulse=gain*weight*wave.w*(1-q)*(1-q);
                p[0]+=dx*impulse;
                p[1]+=dy*impulse;
            }
        }
    }
    void resolve(int sheet) {
        // Minimize area-weighted squared travel under the separation
        // constraints. Each active pair has one nonnegative multiplier.
        // A pair can give pressure back as its neighbors move. This keeps
        // the equilibrium continuous when another contact becomes active.
        const auto &candidates = pairs[sheet];
        if (candidates.empty())
            return;
        fill_n(contactPressure.begin(), candidates.size(), 0.f);
        for (int pass = 0; pass < 16; ++pass) {
            nearby.clear();
            bool crowded = false;
            for (size_t i = 0; i < candidates.size(); ++i) {
                Pair p = candidates[i];
                float a = radius[p.i], b = radius[p.j];
                if (a == 0 || b == 0)
                    continue;
                const auto &x = records[p.i];
                const auto &y = records[p.j];
                const float dx = x[0] - y[0], dy = x[1] - y[1];
                // A bead can slip around its neighbor as the current bends.
                // Tilt the constraint toward the free separation, retaining
                // a component along the initial axis even at zero distance.
                // All sweeps share one set of axes for a convex solve.
                if (!pass) {
                    // Limit angular response in a cluster of very small caps.
                    float u = (dy*p.nx-dx*p.ny) / max(.028f,a+b);
                    float k = u / sqrtf(1+.42f*u*u);
                    float w = 1 / sqrtf(1+k*k);
                    directions[i] = {(p.nx-k*p.ny)*w, (p.ny+k*p.nx)*w};
                }
                p.nx=directions[i].x;
                p.ny=directions[i].y;
                float gap = dx*p.nx + dy*p.ny;
                if (gap > 1.52f * (a + b) + .012f && contactPressure[i] == 0)
                    continue;
                float minimum = (a + b) * 1.003f;
                crowded |= minimum - gap > .000002f;
                nearby.push_back({p, minimum, contactPressure[i], unsigned(i)});
            }
            if (!crowded)
                break;
            // A full rescan after a batch catches chains that reach past
            // the original neighborhood. Multipliers persist across batches.
            for (int sweep = 0; sweep < 40; ++sweep) {
                float residual = 0;
                for (auto &contact : nearby) {
                    const Pair &p = contact.pair;
                    auto &x = records[p.i];
                    auto &y = records[p.j];
                    float gap = (x[0] - y[0]) * p.nx + (x[1] - y[1]) * p.ny;
                    float change = max(-contact.total, (contact.minimum - gap) * 1.28f);
                    if (abs(change) < .00000008f)
                        continue;
                    contact.total += change;
                    residual = max(residual, abs(change));
                    float di = p.share * change, dj = change - di;
                    x[0] += p.nx * di;
                    x[1] += p.ny * di;
                    y[0] -= p.nx * dj;
                    y[1] -= p.ny * dj;
                }
                if (residual < .00000065f)
                    break;
            }
            for (const auto &p : nearby)
                contactPressure[p.index] = p.total;
        }
    }
};
