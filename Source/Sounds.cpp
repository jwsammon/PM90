#include "Sounds.h"
#include <cmath>
#include <algorithm>

namespace pm
{
namespace
{
    constexpr double twoPi = 6.283185307179586;
    struct Noise { uint32_t s; explicit Noise (uint32_t seed = 22222) : s (seed) {} float next() { s = s * 1664525u + 1013904223u; return (float) ((int32_t) s) / 2147483648.0f; } };
    struct BQ
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        float run (float x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return (float) y; }
        static BQ make (int type, double sr, double f, double q)
        {
            BQ b; const double w = twoPi * std::min (f, 0.45 * sr) / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            if (type == 0) { b.b0 = (1 - c) / 2 / a0; b.b1 = (1 - c) / a0; b.b2 = b.b0; }           // low-pass
            else if (type == 1) { b.b0 = (1 + c) / 2 / a0; b.b1 = -(1 + c) / a0; b.b2 = b.b0; }     // high-pass
            else { b.b0 = al / a0; b.b1 = 0; b.b2 = -al / a0; }                                       // band-pass
            b.a1 = -2 * c / a0; b.a2 = (1 - al) / a0; return b;
        }
    };
    void finish (std::vector<float>& x, float peak)
    {
        float m = 0; for (float v : x) m = std::max (m, std::abs (v));
        if (m > 0) for (auto& v : x) v *= peak / m;
        const int f = std::min ((int) x.size(), 64);
        for (int i = 0; i < f; ++i) x[x.size() - 1 - (size_t) i] *= (float) i / (float) f;
    }
    float metal (double t, double scale)
    {
        static const double f[] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
        float s = 0; for (double fr : f) s += std::sin (twoPi * fr * scale * t) >= 0 ? 1.0f : -1.0f;
        return s / 6.0f;
    }

    struct SnareDef { double tone1, tone2, toneDecay, noiseDecay, hp, lp, toneMix, drive, len; };
    std::vector<float> snare (const SnareDef& d, double sr, uint32_t seed)
    {
        std::vector<float> x ((size_t) (d.len * sr)); Noise nz (seed);
        auto h = BQ::make (1, sr, d.hp, 0.7), l = BQ::make (0, sr, d.lp, 0.7);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            const double tone = d.toneMix * (std::sin (twoPi * d.tone1 * t * (1.0 + 0.3 * std::exp (-t / 0.01))) * 0.7 + std::sin (twoPi * d.tone2 * t) * 0.3) * std::exp (-t / d.toneDecay);
            const double noise = l.run (h.run (nz.next())) * std::exp (-t / d.noiseDecay);
            x[i] = (float) std::tanh (d.drive * (tone + noise)) ;
        }
        return x;
    }
    struct ClapDef { double bp, q, gap, tail, len; int bursts; };
    std::vector<float> clap (const ClapDef& d, double sr, uint32_t seed)
    {
        std::vector<float> x ((size_t) (d.len * sr)); Noise nz (seed);
        auto b = BQ::make (2, sr, d.bp, d.q), b2 = BQ::make (2, sr, d.bp * 1.7, d.q);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / sr;
            double e = 0;
            for (int k = 0; k < d.bursts; ++k) { const double t0 = k * d.gap; if (t >= t0) e += std::exp (-(t - t0) / 0.005); }
            const double tt = d.bursts * d.gap;
            if (t >= tt) e += 0.8 * std::exp (-(t - tt) / d.tail);
            const float n = nz.next();
            x[i] = (b.run (n) + 0.5f * b2.run (n)) * (float) e;
        }
        return x;
    }
}

const char* rollSoundName (int i)
{
    static const char* n[kNumRollSounds] = {
        "909 Snare", "808 Snare", "Tight Snare", "Fat Snare", "Rim Snare", "Noise Snare", "Garage Snare", "Breaks Snare", "Trap Snare", "Big Room Snare",
        "909 Clap", "808 Clap", "Tight Clap", "Big Clap", "Layered Clap", "Room Clap",
        "Rim", "Clave", "Conga", "Wood Block", "Shaker", "Tom Click" };
    return n[std::clamp (i, 0, kNumRollSounds - 1)];
}

SamplePtr makeRollSound (int i, double sr)
{
    i = std::clamp (i, 0, kNumRollSounds - 1);
    auto s = std::make_shared<Sample>(); s->sampleRate = sr; s->name = rollSoundName (i);
    auto& x = s->l;
    static const SnareDef sn[10] = {
        { 185, 330, 0.06, 0.12, 1500, 9000, 0.8, 1.0, 0.30 },   // 909
        { 165, 240, 0.09, 0.10, 2500, 8000, 1.0, 1.0, 0.30 },   // 808
        { 230, 410, 0.03, 0.05, 2000, 11000, 0.6, 1.0, 0.15 },  // tight
        { 150, 260, 0.10, 0.20, 900, 7000, 1.1, 1.6, 0.40 },    // fat
        { 400, 1700, 0.02, 0.06, 3000, 12000, 1.2, 1.2, 0.15 }, // rim snare
        { 200, 300, 0.01, 0.15, 1200, 14000, 0.1, 1.0, 0.30 },  // noise
        { 210, 380, 0.05, 0.09, 1800, 10000, 0.7, 1.3, 0.25 },  // garage
        { 175, 310, 0.07, 0.14, 1000, 8000, 0.9, 2.0, 0.35 },   // breaks
        { 250, 450, 0.03, 0.08, 2500, 15000, 0.5, 1.0, 0.20 },  // trap
        { 170, 290, 0.08, 0.25, 800, 12000, 1.0, 2.2, 0.50 } }; // big room
    static const ClapDef cl[6] = {
        { 1200, 1.2, 0.011, 0.12, 0.40, 3 }, { 1000, 1.0, 0.010, 0.18, 0.45, 3 }, { 1500, 1.5, 0.008, 0.06, 0.20, 3 },
        { 1100, 0.9, 0.012, 0.25, 0.60, 4 }, { 1300, 1.0, 0.013, 0.15, 0.45, 4 }, { 900, 0.8, 0.011, 0.40, 0.80, 3 } };
    if (i < 10) { x = snare (sn[i], sr, 1000u + (uint32_t) i); finish (x, 0.85f); return s; }
    if (i < 16) { x = clap (cl[i - 10], sr, 2000u + (uint32_t) i); finish (x, 0.8f); return s; }
    Noise nz (3000u + (uint32_t) i);
    switch (i)
    {
        case 16: x.resize ((size_t) (0.08 * sr)); for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; x[k] = (float) (std::sin (twoPi * 1700 * t) * std::exp (-t / 0.008) + 0.6 * std::sin (twoPi * 480 * t) * std::exp (-t / 0.015)) + 0.3f * nz.next() * (float) std::exp (-t / 0.001); } break;
        case 17: x.resize ((size_t) (0.06 * sr)); for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; x[k] = (float) (std::sin (twoPi * 2500 * t) * std::exp (-t / 0.012)); } break;
        case 18: { x.resize ((size_t) (0.3 * sr)); double ph = 0; for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; ph += twoPi * (330 + 80 * std::exp (-t / 0.01)) / sr; x[k] = (float) (std::sin (ph) * std::exp (-t / 0.12)) + 0.2f * nz.next() * (float) std::exp (-t / 0.003); } break; }
        case 19: x.resize ((size_t) (0.08 * sr)); for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; x[k] = (float) (std::sin (twoPi * 800 * t) * std::exp (-t / 0.02) + 0.5 * std::sin (twoPi * 1900 * t) * std::exp (-t / 0.01)); } break;
        case 20: { x.resize ((size_t) (0.15 * sr)); auto h = BQ::make (1, sr, 5000, 0.7); for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; const double e = t < 0.012 ? t / 0.012 : std::exp (-(t - 0.012) / 0.04); x[k] = h.run (nz.next()) * (float) e; } break; }
        default: { x.resize ((size_t) (0.25 * sr)); double ph = 0; for (size_t k = 0; k < x.size(); ++k) { const double t = k / sr; ph += twoPi * (220 + 90 * std::exp (-t / 0.03)) / sr; x[k] = (float) (std::sin (ph) * std::exp (-t / 0.09)) + 0.4f * nz.next() * (float) std::exp (-t / 0.002); } break; }
    }
    finish (x, i == 20 ? 0.55f : 0.8f);
    return s;
}

SamplePtr makeKick (double sr)
{
    auto s = std::make_shared<Sample>(); s->sampleRate = sr; s->name = "PIANOMAN Kick";
    auto& x = s->l; x.resize ((size_t) (0.6 * sr)); double ph = 0; Noise nz;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / sr;
        ph += twoPi * (50.0 + 150.0 * std::exp (-t / 0.03) + 80.0 * std::exp (-t / 0.005)) / sr;
        const double a = t < 0.05 ? 1.0 : std::exp (-(t - 0.05) / 0.25);
        x[i] = std::tanh (1.8f * ((float) (std::sin (ph) * a) + 0.3f * nz.next() * (float) std::exp (-t / 0.002))) / std::tanh (1.8f);
    }
    finish (x, 0.9f);
    return s;
}

SamplePtr makeCrash (double sr)
{
    auto s = std::make_shared<Sample>(); s->sampleRate = sr; s->name = "PIANOMAN Crash";
    auto& x = s->l; x.resize ((size_t) (2.5 * sr)); Noise nz; auto h = BQ::make (1, sr, 4500, 0.7);
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / sr;
        x[i] = h.run (0.6f * metal (t, 3.1) + 0.7f * nz.next()) * (float) (std::exp (-t / 0.8) + 0.6 * std::exp (-t / 0.05));
    }
    finish (x, 0.65f);
    return s;
}

SamplePtr makeTom (int which, double sr)
{
    auto s = std::make_shared<Sample>(); s->sampleRate = sr; s->name = "PIANOMAN Tom";
    const double f0[] = { 180, 135, 100 };
    auto& x = s->l; x.resize ((size_t) (0.5 * sr)); double ph = 0; Noise nz;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = i / sr;
        ph += twoPi * (f0[std::clamp (which, 0, 2)] + 60.0 * std::exp (-t / 0.05)) / sr;
        x[i] = (float) (std::sin (ph) * std::exp (-t / 0.22)) + 0.15f * nz.next() * (float) std::exp (-t / 0.004);
    }
    finish (x, 0.85f);
    return s;
}
} // namespace pm
