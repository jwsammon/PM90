#include "Roll.h"
#include <algorithm>
#include <cmath>

namespace pm
{
double rateBeats (int i)
{
    static const double b[kNumRates] = { 2.0, 1.0, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
    return b[std::clamp (i, 0, kNumRates - 1)];
}
const char* rateName (int i)
{
    static const char* n[kNumRates] = { "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T", "1/64" };
    return n[std::clamp (i, 0, kNumRates - 1)];
}

void Roll::sortLanes() { for (auto& l : lanes) std::sort (l.begin(), l.end(), [] (const Hit& a, const Hit& b) { return a.beat < b.beat; }); }

const StyleDefaults& rollStyle (int i)
{
    //                       bars sR eR smooth curve vS    vE   swing trip  kick         crash clap  barF  endFill        kickFrom
    static const StyleDefaults s[kNumStyles] = {
        { "Tech House",    126, { 8, 1, 5, false,  0.0f, 0.45f, 1.0f, 54, false, kickOutBack, true,  false, false, fillGap,     0.75f }, 0,  0.3f, 0.20f, 1.0f, 0.3f, 0 },
        { "House",         124, { 4, 3, 7, false,  0.0f, 0.50f, 1.0f, 54, false, kickOutBack, true,  true,  true,  fillFlam,    0.75f }, 3,  0.2f, 0.25f, 1.0f, 0.2f, 0 },
        { "Speed Garage",  132, { 4, 3, 6, false,  0.2f, 0.50f, 1.0f, 60, true,  kickOutBack, true,  false, false, fillNone,    0.75f }, 2,  0.2f, 0.20f, 1.1f, 0.5f, 6 },
        { "UK Garage",     132, { 2, 3, 5, false,  0.0f, 0.55f, 1.0f, 64, false, kickOutBack, true,  false, false, fillReverse, 0.75f }, 0,  0.1f, 0.25f, 1.0f, 0.2f, 6 },
        { "Big Room",      128, { 8, 1, 9, false, -0.3f, 0.40f, 1.0f, 50, false, kickRoll,    true,  true,  false, fillGap,     0.50f }, 12, 0.5f, 0.35f, 1.3f, 1.0f, 9 },
        { "Hard Dance",    150, { 4, 3, 7, false,  0.0f, 0.50f, 1.0f, 50, false, kickRoll,    true,  false, false, fillNone,    0.50f }, 5,  0.3f, 0.25f, 1.2f, 0.6f, 13 },
        { "Bassline",      138, { 4, 3, 7, false,  0.0f, 0.50f, 1.0f, 56, false, kickOutBack, true,  false, false, fillFlam,    0.75f }, 0,  0.2f, 0.20f, 1.0f, 0.3f, 6 },
        { "Trance",        138, { 8, 1, 7, true,   0.2f, 0.40f, 1.0f, 50, false, kickOutBack, true,  false, false, fillGap,     0.75f }, 7,  0.6f, 0.40f, 1.3f, 0.7f, 0 },
        { "Hard House",    145, { 4, 3, 7, false,  0.0f, 0.50f, 1.0f, 50, false, kickRoll,    true,  true,  false, fillNone,    0.75f }, 4,  0.3f, 0.20f, 1.1f, 0.5f, 10 },
        { "Techno",        132, { 8, 3, 5, false,  0.0f, 0.40f, 0.9f, 50, false, kickOutBack, false, false, false, fillGap,     0.75f }, 0,  0.7f, 0.50f, 1.2f, 0.4f, 3 },
        { "Jungle / DnB",  172, { 2, 3, 7, false,  0.0f, 0.50f, 1.0f, 50, true,  kickOutBack, true,  false, false, fillTomRun,  0.75f }, 0,  0.2f, 0.20f, 1.0f, 0.4f, 7 },
        { "Breaks",        130, { 2, 3, 7, false,  0.0f, 0.50f, 1.0f, 52, false, kickOutBack, true,  false, true,  fillFlam,    0.75f }, 0,  0.2f, 0.20f, 1.0f, 0.3f, 7 },
        { "Afro House",    122, { 4, 3, 5, false,  0.0f, 0.50f, 1.0f, 56, false, kickOutBack, true,  false, false, fillTomRun,  0.75f }, 0,  0.1f, 0.30f, 1.1f, 0.2f, 18 },
        { "Deep / Minimal",122, { 4, 3, 5, false,  0.0f, 0.30f, 0.8f, 54, false, kickOutBack, false, false, false, fillGap,     0.75f }, 0,  0.4f, 0.40f, 1.0f, 0.1f, 16 },
    };
    return s[std::clamp (i, 0, kNumStyles - 1)];
}

static double shaped (const RollParams& p, double x)
{
    const double pw = std::pow (2.0, -2.0 * std::clamp ((double) p.curve, -1.0, 1.0));
    return std::pow (std::clamp (x, 0.0, 1.0), pw);
}

double rateAt (const RollParams& p, double x)
{
    const double a = rateBeats (p.startRate), b = rateBeats (p.endRate);
    if (p.smooth) return std::exp (std::log (a) + (std::log (b) - std::log (a)) * shaped (p, x));
    // STEPS: pick from the list between start and end (straight values only unless TRIPLETS is on)
    std::vector<int> list;
    const int lo = std::min (p.startRate, p.endRate), hi = std::max (p.startRate, p.endRate);
    for (int i = lo; i <= hi; ++i) if (p.triplets || ! rateIsTriplet (i) || i == p.startRate || i == p.endRate) list.push_back (i);
    if (p.startRate > p.endRate) std::reverse (list.begin(), list.end());
    const int k = std::clamp ((int) std::floor (shaped (p, x) * (double) list.size()), 0, (int) list.size() - 1);
    return rateBeats (list[(size_t) k]);
}

Roll writeRoll (const RollParams& p, std::mt19937& rng)
{
    std::uniform_real_distribution<float> uni (0.0f, 1.0f);
    Roll r;
    const double L = 4.0 * std::clamp (p.lengthBars, 1, 16);
    r.lengthBeats = L;
    auto vel = [&] (double x) { const float v = p.velStart + (p.velEnd - p.velStart) * (float) std::pow (x, 0.8);
                                return (uint8_t) std::clamp ((int) std::round (v * 127.0f + (uni (rng) - 0.5f) * 6.0f), 1, 127); };
    const double swingOff = std::max (0.0, p.swing / 100.0 * 0.5 - 0.25);

    // The roll itself: in STEPS each bar plays one rate, locked to its grid; SMOOTH speeds up continuously
    auto& roll = r.lanes[rollPart];
    if (! p.smooth)
    {
        for (int bar = 0; bar < p.lengthBars; ++bar)
        {
            const double iv = rateAt (p, (bar + 0.5) / p.lengthBars);
            for (double t = bar * 4.0; t < (bar + 1) * 4.0 - 1e-9; t += iv)
            {
                double tt = t;
                if (std::abs (iv - 0.25) < 1e-9 && std::fmod (t, 0.5) > 0.2) tt += swingOff;     // swing the off 1/16s
                roll.push_back ({ tt, vel (t / L), 0 });
            }
        }
    }
    else
        for (double t = 0; t < L - 1e-9; t += rateAt (p, t / L)) roll.push_back ({ t, vel (t / L), 0 });

    // Bar fills: a quick double at the end of every 2nd bar
    if (p.barFills)
        for (int bar = 1; bar < p.lengthBars - 1; bar += 2)
        {
            const double e = (bar + 1) * 4.0;
            roll.push_back ({ e - 0.25, vel ((e - 0.25) / L), 0 });
            roll.push_back ({ e - 0.125, vel ((e - 0.125) / L), 0 });
        }

    // End fill on the last beat
    auto clearLast = [&] (std::vector<Hit>& v) { v.erase (std::remove_if (v.begin(), v.end(), [&] (const Hit& h) { return h.beat >= L - 1.0 - 1e-9 && h.beat < L; }), v.end()); };
    switch (p.endFill)
    {
        case fillGap: clearLast (roll); break;
        case fillFlam:
            clearLast (roll);
            for (double t : { L - 1.0, L - 0.5 }) { roll.push_back ({ t - 0.06, 80, 0 }); roll.push_back ({ t, 127, 0 }); }
            break;
        case fillTomRun:
            clearLast (roll);
            for (int k = 0; k < 4; ++k) roll.push_back ({ L - 1.0 + k * 0.25, (uint8_t) (100 + k * 8), (uint8_t) (2 + std::min (2, k * 3 / 4)) });
            break;
        case fillReverse:
            clearLast (roll);
            roll.push_back ({ L - 1.0, 120, 1 });     // reverse snare that swells into the drop
            break;
        default: break;
    }

    // Clap layer on every roll hit
    if (p.clap) for (auto& h : roll) if (h.kind == 0) r.lanes[clapPart].push_back ({ h.beat, (uint8_t) std::max (1, h.vel - 10), 0 });

    // Kick: out and back (silent until the drop) or a kick roll
    if (p.kickMode == kickRoll)
    {
        double last = -1.0;      // kicks no faster than 1/32 notes
        for (auto& h : roll)
            if (h.kind == 0 && h.beat >= p.kickRollFrom * L && h.beat < L - (p.endFill == fillGap ? 1.0 : 0.0) && h.beat - last >= 0.125 - 1e-9)
            { r.lanes[kickPart].push_back ({ h.beat, h.vel, 0 }); last = h.beat; }
    }
    if (p.kickMode != kickOff) r.lanes[kickPart].push_back ({ L, 127, 0 });
    if (p.crash) r.lanes[crashPart].push_back ({ L, 120, 0 });
    r.sortLanes();
    return r;
}
} // namespace pm
