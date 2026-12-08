// PM90 engine tests
#include "../Source/RollEngine.h"
#include <iostream>
#include <cmath>
#include <functional>

using namespace pm;
static int failures = 0;
static void check (bool ok, const std::string& what)
{ std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n"; if (! ok) ++failures; }
static const double SR = 48000.0;

// Plays the engine with the DAW running, ppq advancing; 'jump' lets a test move the playhead
static std::vector<float> run (RollEngine& e, double ppqFrom, double ppqTo, double bpm, std::function<double (double)> jump = nullptr, std::vector<std::pair<double, int>> notesAt = {})
{
    std::vector<float> out; double ppq = ppqFrom; const double bps = bpm / 60.0 / SR;
    while (ppq < ppqTo)
    {
        if (jump) ppq = jump (ppq);
        float L[64] = {}, R[64] = {};
        std::vector<NoteOn> no;
        for (auto& na : notesAt) if (na.first >= ppq && na.first < ppq + 64 * bps) no.push_back ({ (int) ((na.first - ppq) / bps) });
        e.setPosition (true, ppq); e.process (L, R, 64, no);
        out.insert (out.end(), L, L + 64);
        ppq += 64 * bps;
    }
    return out;
}
static int firstLoud (const std::vector<float>& x, int from, float thr = 0.02f) { for (int i = from; i < (int) x.size(); ++i) if (std::abs (x[(size_t) i]) > thr) return i; return -1; }

int main()
{
    std::mt19937 rng (3);
    // 1. Tech House: 8 bars, 1/4 -> 1/16, gap on the last beat, kick + crash on the drop
    {
        auto rp = rollStyle (0).rp;
        auto r = writeRoll (rp, rng);
        int perBar[8] = {};
        for (auto& h : r.lanes[rollPart]) perBar[(int) (h.beat / 4)]++;
        std::cout << "    hits per bar:"; for (int b : perBar) std::cout << " " << b; std::cout << "\n";
        bool gap = true; for (auto& h : r.lanes[rollPart]) gap &= ! (h.beat >= 31.0);
        bool velUp = r.lanes[rollPart].front().vel < r.lanes[rollPart].back().vel;
        check (perBar[0] == 4 && perBar[7] >= 12 && perBar[7] > perBar[3] && perBar[3] >= perBar[0], "STEPS: speeds up bar by bar from 1/4 to 1/16");
        check (gap && velUp, "gap on the last beat, and the hits get louder");
        check (r.lanes[kickPart].size() == 1 && r.lanes[kickPart][0].beat == 32 && r.lanes[crashPart][0].beat == 32, "kick out and back + crash on the drop");
    }
    // 2. SMOOTH speeds up continuously
    {
        RollParams rp; rp.smooth = true; rp.startRate = 1; rp.endRate = 7; rp.lengthBars = 4; rp.endFill = fillNone;
        auto r = writeRoll (rp, rng);
        bool mono = true; const auto& h = r.lanes[rollPart];
        for (size_t i = 2; i < h.size(); ++i) mono &= (h[i].beat - h[i - 1].beat) <= (h[i - 1].beat - h[i - 2].beat) + 1e-9;
        check (mono && std::abs (h[1].beat - h[0].beat - 1.0) < 0.05, "SMOOTH: every gap shorter than the last");
    }

    // 3. DROP AT BAR 17 at 126 BPM: roll starts on bar 9, kick + crash exactly on bar 17
    RollEngine e; e.prepare (SR, 64);
    auto roll = std::make_shared<Roll> (writeRoll (rollStyle (0).rp, rng));
    e.setRoll (roll);
    EngineParams ep; ep.bpm = 126; ep.dropBar = 17; ep.riser = 0; e.setParams (ep);
    const double bps = 126.0 / 60.0 / SR;
    {
        auto out = run (e, 0, 68, 126);
        const int start = firstLoud (out, 0), drop = firstLoud (out, (int) (63.5 / bps), 0.3f);
        std::cout << "    roll starts at beat " << start * bps << " (expect 32 = bar 9), drop hit at beat " << drop * bps << " (expect 64 = bar 17)\n";
        check (std::abs (start * bps - 32.0) < 2 * bps, "roll starts exactly on bar 9");
        check (std::abs (drop * bps - 64.0) < 2 * bps, "kick and crash land exactly on bar 17");
    }
    // 4. Starting playback half-way through, and looping back: still lands on the drop
    {
        RollEngine e2; e2.prepare (SR, 64); e2.setRoll (roll); e2.setParams (ep);
        auto out = run (e2, 50.0, 66.0, 126);
        const int drop = firstLoud (out, (int) ((63.5 - 50.0) / bps), 0.3f);
        check (std::abs ((50.0 + drop * bps) - 64.0) < 2 * bps, "started half-way through: drop still exactly on bar 17");
        RollEngine e3; e3.prepare (SR, 64); e3.setRoll (roll); e3.setParams (ep);
        bool jumped = false;
        auto out3 = run (e3, 56.0, 75.0, 126, [&] (double q) { if (! jumped && q >= 60.0) { jumped = true; return 48.0; } return q; });
        // (the jump happens at a 64-sample block edge, so allow one block)
        // after the jump back to beat 48, the next drop is still at beat 64 -> (60-56) + (64-48) beats into the render
        const int d3 = firstLoud (out3, (int) (((60 - 56) + (63.5 - 48)) / bps), 0.3f);
        check (std::abs (d3 * bps - ((60 - 56) + (64 - 48))) < 66 * bps, "looping back inside the roll: drop still exactly on bar 17");
    }
    // 5. MIDI NOTE mode: note at beat 10 with a 4-bar roll -> drop at beat 26
    {
        RollParams rp = rollStyle (0).rp; rp.lengthBars = 4;
        RollEngine e4; e4.prepare (SR, 64); e4.setRoll (std::make_shared<Roll> (writeRoll (rp, rng)));
        EngineParams p4 = ep; p4.trigger = midiNote; e4.setParams (p4);
        auto out = run (e4, 0, 28, 126, nullptr, { { 10.0, 0 } });
        const int s = firstLoud (out, 0), d = firstLoud (out, (int) (25.5 / bps), 0.3f);
        check (std::abs (s * bps - 10.0) < 2 * bps && std::abs (d * bps - 26.0) < 2 * bps, "MIDI NOTE: roll starts on the note, drop 4 bars later");
    }
    // 6. Pitch rise: +12 st by the end (Clave sound, a pure tone)
    {
        RollParams rp; rp.lengthBars = 2; rp.startRate = 3; rp.endRate = 3; rp.endFill = fillNone; rp.kickMode = kickOff; rp.crash = false;
        RollEngine e5; e5.prepare (SR, 64); e5.setRoll (std::make_shared<Roll> (writeRoll (rp, rng))); e5.setRollSound (makeRollSound (17));
        EngineParams p5; p5.bpm = 120; p5.dropBar = 3; p5.pitchRise = 12; e5.setParams (p5);
        auto out = run (e5, 0, 8.2, 120);
        auto freq = [&] (double beat) { int a = (int) (beat / (120.0 / 60.0 / SR)) + 50, zc = 0; for (int i = a; i < a + 1000; ++i) zc += (out[(size_t) i] < 0) != (out[(size_t) i + 1] < 0); return zc * SR / 2000.0; };
        const double f0 = freq (0.0), f1 = freq (7.5);
        std::cout << "    pitch rise: first hit " << f0 << " Hz, last hit " << f1 << " Hz\n";
        check (f1 / f0 > 1.8 && f1 / f0 < 2.0, "PITCH RISE 12: the end of the roll is (almost) an octave up");
    }
    // 7. Reverse snare ends on the drop; limiter keeps peaks under -1 dBFS
    {
        RollParams rp = rollStyle (3).rp;     // UK Garage: reverse snare
        RollEngine e6; e6.prepare (SR, 64); e6.setRoll (std::make_shared<Roll> (writeRoll (rp, rng)));
        EngineParams p6; p6.bpm = 132; p6.dropBar = 3;
        e6.setParams (p6);
        auto out = run (e6, 0, 12, 132);
        RollEngine e7; e7.prepare (SR, 64); e7.setRoll (std::make_shared<Roll> (writeRoll (rollStyle (4).rp, rng)));
        EngineParams p7; p7.bpm = 128; p7.dropBar = 9; p7.riser = 1.0f; p7.space = 1.0f;
        for (auto& ps : p7.parts) { ps.levelDb = 6; ps.drive = 1; }
        e7.setParams (p7);
        auto loud = run (e7, 0, 40, 128);
        float pk = 0; for (float v : loud) pk = std::max (pk, std::abs (v));
        const double b6 = 132.0 / 60.0 / SR;
        double eA = 0, eB = 0;
        for (int i = (int) (7.0 / b6); i < (int) (7.4 / b6); ++i) eA += out[(size_t) i] * out[(size_t) i];
        for (int i = (int) (7.6 / b6); i < (int) (7.99 / b6); ++i) eB += out[(size_t) i] * out[(size_t) i];
        std::cout << "    reverse snare: " << 10 * std::log10 (eA + 1e-12) << " dB -> " << 10 * std::log10 (eB + 1e-12) << " dB\n";
        std::cout << "    loudest sample with everything at max: " << 20 * std::log10 (pk) << " dBFS\n";
        check (eB > eA * 2, "REVERSE SNARE swells up into the drop");
        check (pk <= 0.8913f, "safety limiter: never above -1 dBFS");
    }
    // 8. MIDI file + audio render
    {
        e.setParams (ep);
        auto f = e.makeMidiFile();
        int ons = 0; for (size_t i = 0; i + 2 < f.size(); ++i) if (f[i] == 0x99 && f[i + 2] > 0) ++ons;
        int hits = 0; for (auto& l : roll->lanes) hits += (int) l.size();
        check (ons == hits, "MIDI file: every hit (" + std::to_string (hits) + ")");
        std::vector<float> L, R; e.renderAudio (44100, L, R);
        check ((int) L.size() == (int) std::round (36.0 * 60.0 / 126.0 * 44100), "audio: the roll + 1 bar after the drop");
    }

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nFAILURES: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}
