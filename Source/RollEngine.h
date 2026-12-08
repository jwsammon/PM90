#pragma once
// PM90 – plays the roll so it lands exactly on the drop.

#include "Roll.h"
#include "Sounds.h"
#include <atomic>
#include <memory>

namespace pm
{
struct PartSettings { float levelDb = 0, tune = 0, pan = 0, drive = 0, space = 0; bool mute = false, solo = false; };

enum Trigger { dropAtBar = 0, midiNote };

struct EngineParams
{
    int trigger = dropAtBar;
    int dropBar = 17;
    double bpm = 126.0;
    float pitchRise = 0, filterSweep = 0, space = 0, width = 1, riser = 0;
    std::array<PartSettings, numParts> parts {};
    float volumeDb = 0;
};

struct NoteOn { int offset; };

class RollEngine
{
public:
    RollEngine();
    void prepare (double sampleRate, int maxBlock);
    void setParams (const EngineParams& np) { p = np; }
    void setPosition (bool playing, double ppqAtStart) { hostPlaying = playing; ppqStart = ppqAtStart; }
    void setRoll (std::shared_ptr<const Roll> r) { std::atomic_store (&roll, std::move (r)); }
    std::shared_ptr<const Roll> getRoll() const { return std::atomic_load (&roll); }
    void setRollSound (SamplePtr s) { std::atomic_store (&rollSound, std::move (s)); }
    SamplePtr getRollSound() const { return std::atomic_load (&rollSound); }

    void process (float* left, float* right, int n, const std::vector<NoteOn>& notes);
    void audition() { auditionRequest = true; }
    void stopAudition() { auditionStop = true; }

    // Display: 0 waiting, 1 rolling, 2 just dropped
    int getState() const noexcept { return stateNow.load(); }
    double getPositionBeats() const noexcept { return posNow.load(); }    // from the start of the roll (< 0 = before it)
    bool isAuditioning() const noexcept { return auditioning.load(); }

    // Offline: the roll into the drop (+1 bar), and a MIDI file of it
    void renderAudio (double sampleRate, std::vector<float>& outL, std::vector<float>& outR) const;
    std::vector<uint8_t> makeMidiFile() const;

private:
    struct Voice { SamplePtr s; double pos = 0, rate = 1; float gl = 0, gr = 0, drive = 0, send = 0; int part = 0, wait = 0; bool reverse = false, on = false, filtered = false; };
    struct SVF { float ic1 = 0, ic2 = 0;
                 void run (float x, float g, float k, float& lp, float& bp, float& hp)
                 { const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2; const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                   ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; lp = v2; bp = v1; hp = x - k * v1 - v2; } };
    struct Comb { std::vector<float> b; int i = 0; float store = 0; float run (float x, float fb, float damp) { float y = b[(size_t) i]; store = y * (1 - damp) + store * damp; b[(size_t) i] = x + store * fb; if (++i >= (int) b.size()) i = 0; return y; } };
    struct AP { std::vector<float> b; int i = 0; float run (float x) { float y = b[(size_t) i]; float o = -x + y; b[(size_t) i] = x + y * 0.5f; if (++i >= (int) b.size()) i = 0; return o; } };

    void processRel (float* left, float* right, int n, bool active, double rel0);
    void trigger (int lane, const Hit& h, int offset, double x);

    double sr = 48000.0;
    EngineParams p;
    bool hostPlaying = false; double ppqStart = 0;
    std::shared_ptr<const Roll> roll;
    SamplePtr rollSound, clapSound, kickSound, crashSound;
    std::array<SamplePtr, 3> toms;

    // MIDI NOTE mode and AUDITION clocks
    bool noteActive = false; double noteStartPpq = 0, noteClock = 0;
    std::atomic<bool> auditionRequest { false }, auditionStop { false }, auditioning { false };
    double auditionClock = 0;

    std::array<Voice, 32> voices; int nextVoice = 0;
    struct Pending { int offset; int lane; Hit h; double x; };
    std::array<Pending, 256> pending; int numPending = 0;
    SVF fL, fR, riserF; uint32_t noiseState = 12345; float riserEnv = 0;
    std::array<Comb, 8> combL, combR; std::array<AP, 4> apL, apR;
    float limEnv = 0;
    std::atomic<int> stateNow { 0 }; std::atomic<double> posNow { -1.0 };
};
} // namespace pm
