#pragma once
// PM98 – Drum Finder: sorts the one-shots in your sample folders (Splice included) into the 10 lanes.
// Everything stays on your computer.

#include <juce_core/juce_core.h>
#include "Lanes.h"

namespace pm
{
class DrumFinder : private juce::Thread
{
public:
    DrumFinder() : juce::Thread ("PM98 Drum Finder") {}
    ~DrumFinder() override { stopThread (4000); }

    static int classify (const juce::File& f);           // lane, or -1 if it isn't a drum one-shot
    static juce::File spliceFolder();                    // the usual Splice folder, if it exists

    void scan (const juce::File& folder);                // runs in the background
    bool isScanning() const { return isThreadRunning(); }
    int filesChecked() const { return checked.load(); }
    juce::File getFolder() const { const juce::ScopedLock sl (lock); return folder; }

    juce::Array<juce::File> sounds (int lane) const { const juce::ScopedLock sl (lock); return found[(size_t) lane]; }
    int count (int lane) const { const juce::ScopedLock sl (lock); return found[(size_t) lane].size(); }
    int total() const { int t = 0; for (int l = 0; l < kLanes; ++l) t += count (l); return t; }

private:
    void run() override;
    juce::CriticalSection lock;
    juce::File folder;
    std::array<juce::Array<juce::File>, kLanes> found;
    std::atomic<int> checked { 0 };
};
} // namespace pm
