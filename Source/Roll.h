#pragma once
// PM90 – the roll: styles and the roll writer.

#include <cmath>
#include <array>
#include <vector>
#include <random>
#include <cstdint>
#include <string>

namespace pm
{
// Parts of the build-up (grid lanes + riser)
enum Part { rollPart = 0, clapPart, kickPart, crashPart, riserPart, numParts };
inline const char* partName (int p) { static const char* n[] = { "ROLL", "CLAP", "KICK", "CRASH", "RISER" }; return n[p < 0 ? 0 : (p >= numParts ? numParts - 1 : p)]; }
constexpr int kHitLanes = 4;     // roll, clap, kick, crash have hits; the riser is a sweep

// Roll rates, slowest to fastest
constexpr int kNumRates = 10;
double rateBeats (int i);
const char* rateName (int i);
inline bool rateIsTriplet (int i) { return i == 2 || i == 4 || i == 6 || i == 8; }

enum KickMode { kickOff = 0, kickOutBack, kickRoll };
enum EndFill { fillNone = 0, fillGap, fillFlam, fillTomRun, fillReverse, numEndFills };
inline const char* endFillName (int f) { static const char* n[] = { "None", "Gap", "Flam", "Tom run", "Reverse snare" }; return n[f < 0 ? 0 : (f >= numEndFills ? numEndFills - 1 : f)]; }

struct RollParams
{
    int lengthBars = 8;
    int startRate = 1, endRate = 5;   // 1/4 -> 1/16
    bool smooth = false;
    float curve = 0.0f;               // -1 speeds up late .. +1 speeds up early
    float velStart = 0.45f, velEnd = 1.0f;
    float swing = 50.0f;
    bool triplets = false;
    int kickMode = kickOutBack;
    bool crash = true, clap = false, barFills = false;
    int endFill = fillGap;
    float kickRollFrom = 0.75f;       // KICK ROLL starts this far through
};

struct Hit
{
    double beat = 0;     // from the start of the roll; == length means on the drop
    uint8_t vel = 100;
    uint8_t kind = 0;    // roll lane: 0 normal, 1 reverse snare, 2/3/4 tom high/mid/low
    bool operator== (const Hit& o) const { return std::abs (beat - o.beat) < 1e-9 && vel == o.vel && kind == o.kind; }
};

struct Roll
{
    double lengthBeats = 32;
    std::array<std::vector<Hit>, kHitLanes> lanes;
    void sortLanes();
    bool operator== (const Roll& o) const { return std::abs (lengthBeats - o.lengthBeats) < 1e-9 && lanes == o.lanes; }
};

// Styles (each sets all the controls)
struct StyleDefaults
{
    const char* name;
    int bpm;
    RollParams rp;
    float pitchRise, filterSweep, space, width, riser;
    int rollSound;
};
constexpr int kNumStyles = 14;
const StyleDefaults& rollStyle (int i);

Roll writeRoll (const RollParams& p, std::mt19937& rng);
double rateAt (const RollParams& p, double x);        // beats between hits at progress x (0..1)
} // namespace pm
