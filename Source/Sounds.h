#pragma once
// PM90 – built-in sounds (made from scratch, no samples needed).

#include <vector>
#include <memory>
#include <string>

namespace pm
{
struct Sample
{
    std::vector<float> l, r;
    double sampleRate = 48000.0;
    std::string name;
    bool builtIn = true;
    int length() const { return (int) l.size(); }
};
using SamplePtr = std::shared_ptr<const Sample>;

constexpr int kNumRollSounds = 22;
const char* rollSoundName (int i);
SamplePtr makeRollSound (int i, double sr = 48000.0);
SamplePtr makeKick (double sr = 48000.0);
SamplePtr makeCrash (double sr = 48000.0);
SamplePtr makeTom (int which, double sr = 48000.0);     // 0 high, 1 mid, 2 low
} // namespace pm
