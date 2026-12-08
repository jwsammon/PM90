#pragma once
// Drum lane names shared with PM98 (used by Drum Finder).

#include <array>
#include <cstdint>
#include <string>

namespace pm
{
constexpr int kLanes = 10;


enum Lane { kick = 0, snare, clap, closedHat, openHat, rim, shaker, tom, perc, crash };

inline const char* laneName (int l)
{
    static const char* n[] = { "KICK", "SNARE", "CLAP", "CLOSED HAT", "OPEN HAT", "RIM", "SHAKER", "TOM", "PERC", "CRASH" };
    return n[l < 0 ? 0 : (l >= kLanes ? kLanes - 1 : l)];
}
// MIDI notes (General MIDI drum map, the same as Ableton's Drum Rack: C1 = 36 = kick)
inline int laneNote (int l)
{
    static const int n[] = { 36, 38, 39, 42, 46, 37, 70, 45, 63, 49 };
    return n[l < 0 ? 0 : (l >= kLanes ? kLanes - 1 : l)];
}
inline int noteToLane (int note)
{
    for (int l = 0; l < kLanes; ++l) if (laneNote (l) == note) return l;
    switch (note) { case 35: return kick; case 40: return snare; case 44: return closedHat; case 41: case 43: case 47: case 48: case 50: return tom;
                    case 51: case 52: case 55: case 57: case 59: return crash; case 54: case 69: return shaker; default: break; }
    return -1;
}

} // namespace pm
