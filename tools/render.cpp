#define _CRT_SECURE_NO_WARNINGS   // fopen is fine here (MSVC C4996)
// Offline renderer.
//   render <out.csv> [program number, from 1] [seconds] [sample rate]   A, B, C, multiple trigger in volts, every 1 ms
//   render --bench [limit %]   CPU of the engine at 48 and 96 kHz; fails above the limit
#include "../core/Presets.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace sq10;

static double bench (double fs)
{
    Engine e; e.prepare (fs);
    auto p = factoryPresets()[1];
    p.params.clock = 0.9f; p.params.drift = 1.0f;
    e.setParams (p.params); e.setPatch (p.patch); e.start();
    const int n = (int) (20.0 * fs);
    double sum = 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < n; ++i) sum += e.tick().a;
    const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    if (sum == 12345.678) std::printf (" ");
    return 100.0 * took / 20.0;
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::strcmp (argv[1], "--bench") == 0)
    {
        const double limit = argc > 2 ? std::atof (argv[2]) : 5.0;
        const double a = bench (48000.0), b = bench (96000.0);
        std::printf ("CPU of one core: %.3f%% at 48 kHz, %.3f%% at 96 kHz (limit %.1f%%)\n", a, b, limit);
        return a < limit && b < limit ? 0 : 1;
    }
    if (argc < 2) { std::printf ("usage: render <out.csv> [program] [seconds] [rate] | render --bench [limit]\n"); return 2; }
    const auto& presets = factoryPresets();
    const int program = argc > 2 ? std::atoi (argv[2]) : 2;
    const double seconds = argc > 3 ? std::atof (argv[3]) : 8.0;
    const double fs = argc > 4 ? std::atof (argv[4]) : 48000.0;
    if (program < 1 || program > (int) presets.size()) { std::printf ("no program %d\n", program); return 2; }
    std::FILE* f = std::fopen (argv[1], "w");
    if (f == nullptr) { std::printf ("cannot write %s\n", argv[1]); return 1; }
    Engine e; e.prepare (fs);
    e.setParams (presets[(size_t) program - 1].params); e.setPatch (presets[(size_t) program - 1].patch); e.start();
    std::fprintf (f, "seconds,step,a,b,c,mtrig\n");
    const int every = (int) (fs / 1000.0);
    for (int i = 0; i < (int) (seconds * fs); ++i)
    {
        const auto o = e.tick();
        if (i % every == 0) std::fprintf (f, "%.3f,%d,%.4f,%.4f,%.4f,%.2f\n", i / fs, e.lamps().step + 1, o.a, o.b, o.c, o.multiTrig);
    }
    std::fclose (f);
    std::printf ("%s: %s\n", argv[1], presets[(size_t) program - 1].name);
    return 0;
}
