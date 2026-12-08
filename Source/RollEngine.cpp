#include "RollEngine.h"
#include <cmath>
#include <cstring>
#include <algorithm>

namespace pm
{
namespace { constexpr float kPi = 3.14159265f; inline float svfG (double sr, double f) { return (float) std::tan (3.141592653589793 * std::min (f, 0.45 * sr) / sr); } }

RollEngine::RollEngine()
{
    rollSound = makeRollSound (0); clapSound = makeRollSound (10); kickSound = makeKick(); crashSound = makeCrash();
    for (int i = 0; i < 3; ++i) toms[(size_t) i] = makeTom (i);
    roll = std::make_shared<Roll>();
}

void RollEngine::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& v : voices) v = Voice();
    numPending = 0;
    const int cl[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, al[4] = { 556, 441, 341, 225 };
    const double sc = sr / 44100.0;
    for (int i = 0; i < 8; ++i) { combL[(size_t) i].b.assign ((size_t) (cl[i] * sc), 0.0f); combR[(size_t) i].b.assign ((size_t) ((cl[i] + 23) * sc), 0.0f); }
    for (int i = 0; i < 4; ++i) { apL[(size_t) i].b.assign ((size_t) (al[i] * sc), 0.0f); apR[(size_t) i].b.assign ((size_t) ((al[i] + 23) * sc), 0.0f); }
    fL = fR = riserF = SVF(); riserEnv = 0; limEnv = 0;
}

void RollEngine::trigger (int lane, const Hit& h, int offset, double x)
{
    if (numPending < (int) pending.size()) pending[(size_t) numPending++] = { offset, lane, h, x };
}

void RollEngine::process (float* left, float* right, int n, const std::vector<NoteOn>& notes)
{
    const auto r = std::atomic_load (&roll);
    const double L = r ? r->lengthBeats : 32.0;
    const double bps = std::max (20.0, p.bpm) / 60.0 / sr;

    if (auditionStop.exchange (false)) auditioning = false;
    if (auditionRequest.exchange (false)) { auditioning = true; auditionClock = 0.0; }

    bool active = false; double rel0 = 0;
    if (auditioning)
    {
        active = true; rel0 = auditionClock;
        auditionClock += n * bps;
        if (auditionClock > L + 4.0) auditioning = false;      // stop a bar after the drop
    }
    else if (p.trigger == dropAtBar)
    {
        if (hostPlaying) { active = true; rel0 = ppqStart - ((p.dropBar - 1) * 4.0 - L); }
    }
    else
    {
        for (auto& no : notes)
        {
            noteActive = true;
            if (hostPlaying) noteStartPpq = ppqStart + no.offset * bps;
            else noteClock = -no.offset * bps;
        }
        if (noteActive)
        {
            active = true;
            rel0 = hostPlaying ? ppqStart - noteStartPpq : noteClock;
            if (! hostPlaying) noteClock += n * bps;
            if (rel0 > L + 8.0) noteActive = false;
        }
    }
    processRel (left, right, n, active, rel0);
}

void RollEngine::processRel (float* left, float* right, int n, bool active, double rel0)
{
    const bool mono = left == right;
    const auto r = std::atomic_load (&roll);
    const auto rs = std::atomic_load (&rollSound);
    const double L = r ? r->lengthBeats : 32.0;
    const double bps = std::max (20.0, p.bpm) / 60.0 / sr;
    const double beatSamples = 1.0 / bps;
    const double rel1 = rel0 + n * bps;

    // Hits in this block
    numPending = 0;
    if (active && r)
        for (int lane = 0; lane < kHitLanes; ++lane)
            for (const auto& h : r->lanes[(size_t) lane])
            {
                // a reverse snare starts a beat early, so it can end on the drop
                const double t = h.beat;
                if (t >= rel0 && t < rel1) trigger (lane, h, (int) ((t - rel0) / bps), std::clamp (t / L, 0.0, 1.0));
            }
    std::sort (pending.begin(), pending.begin() + numPending, [] (const Pending& a, const Pending& b) { return a.offset < b.offset; });

    bool anySolo = false; for (auto& ps : p.parts) anySolo |= ps.solo;
    auto audible = [&] (int part) { return ! p.parts[(size_t) part].mute && (! anySolo || p.parts[(size_t) part].solo); };
    const float vol = std::pow (10.0f, p.volumeDb / 20.0f);
    const float riserLvl = p.riser * std::pow (10.0f, p.parts[riserPart].levelDb / 20.0f);
    int pi = 0;

    for (int i = 0; i < n; ++i)
    {
        while (pi < numPending && pending[(size_t) pi].offset <= i)
        {
            const auto& e = pending[(size_t) pi++];
            const int part = e.lane;
            const auto& ps = p.parts[(size_t) part];
            SamplePtr s = part == rollPart ? (e.h.kind >= 2 ? toms[(size_t) (e.h.kind - 2)] : rs) : part == clapPart ? clapSound : part == kickPart ? kickSound : crashSound;
            if (! s || s->length() < 2) continue;
            auto& v = voices[(size_t) nextVoice]; nextVoice = (nextVoice + 1) % (int) voices.size();
            v = Voice();
            v.s = s; v.on = true; v.part = part;
            const bool riseable = part == rollPart || part == clapPart;
            const float tune = ps.tune + (riseable ? p.pitchRise * (float) e.x : 0.0f);
            v.rate = s->sampleRate / sr * std::pow (2.0, tune / 12.0);
            const float g = std::pow (10.0f, ps.levelDb / 20.0f) * std::pow ((float) e.h.vel / 127.0f, 1.3f);
            const float pan = std::clamp (ps.pan, -1.0f, 1.0f);
            v.gl = g * std::min (1.0f, 1.0f - pan); v.gr = g * std::min (1.0f, 1.0f + pan);
            v.drive = ps.drive; v.filtered = riseable;
            v.send = ps.space + (riseable ? p.space * (float) e.x : 0.0f);
            if (e.h.kind == 1)
            {
                // reverse snare: plays backwards and finishes exactly one beat later, on the drop
                v.reverse = true;
                const double lenOut = (s->length() - 1) / v.rate;
                v.wait = (int) std::max (0.0, beatSamples - lenOut);
                v.pos = std::min ((double) s->length() - 1.0, beatSamples * v.rate);
            }
        }

        const double rel = rel0 + i * bps;
        const double x = std::clamp (rel / L, 0.0, 1.0);
        const bool inRoll = active && rel >= 0.0 && rel < L;

        float rbL = 0, rbR = 0, dL = 0, dR = 0, sendL = 0, sendR = 0;
        for (auto& v : voices)
        {
            if (! v.on) continue;
            if (v.wait > 0) { --v.wait; continue; }
            const auto& s = *v.s;
            const int i0 = (int) v.pos;
            if (v.reverse ? i0 < 1 : i0 + 1 >= s.length()) { v.on = false; v.s.reset(); continue; }
            const float f = (float) (v.pos - i0);
            float a = s.l[(size_t) i0] + f * (s.l[(size_t) i0 + 1] - s.l[(size_t) i0]);
            float b = s.r.empty() ? a : s.r[(size_t) i0] + f * (s.r[(size_t) i0 + 1] - s.r[(size_t) i0]);
            if (v.drive > 0.01f) { const float k = 1.0f + 4.0f * v.drive; a = std::tanh (k * a) / std::tanh (k); b = std::tanh (k * b) / std::tanh (k); }
            v.pos += v.reverse ? -v.rate : v.rate;
            if (! audible (v.part)) continue;
            const float ol = a * v.gl, orr = b * v.gr;
            if (v.filtered) { rbL += ol; rbR += orr; } else { dL += ol; dR += orr; }
            sendL += ol * v.send; sendR += orr * v.send;
        }

        // Filter sweep on the roll and clap: opens up as the roll goes on
        if (p.filterSweep > 0.001f)
        {
            const double fc = 20000.0 * std::pow (250.0 / 20000.0, p.filterSweep * (inRoll ? 1.0 - x : 0.0));
            const float g = svfG (sr, fc); float lp, bp, hp;
            fL.run (rbL, g, 1.2f, lp, bp, hp); rbL = lp; fR.run (rbR, g, 1.2f, lp, bp, hp); rbR = lp;
        }

        // Riser: filtered noise sweeping up into the drop
        float rz = 0;
        riserEnv = inRoll ? (float) std::pow (x, 1.3) : riserEnv * 0.9993f;
        if (riserLvl > 0.001f && riserEnv > 1e-4f && audible (riserPart))
        {
            noiseState = noiseState * 1664525u + 1013904223u;
            const float nz = (float) ((int32_t) noiseState) / 2147483648.0f;
            const double fc = 150.0 * std::pow (60.0, std::pow (inRoll ? x : 1.0, 1.6));
            float lp, bp, hp; riserF.run (nz, svfG (sr, fc), 0.5f, lp, bp, hp);
            rz = bp * riserLvl * riserEnv * 0.6f;
            const float rs2 = rz * (p.parts[riserPart].space + p.space * (float) x);
            sendL += rs2; sendR += rs2;
        }
        rbL += rz; rbR += rz;

        // Width on the roll bus
        const float w = std::clamp (p.width, 0.0f, 2.0f);
        const float m = 0.5f * (rbL + rbR), sd = 0.5f * (rbL - rbR) * w;
        rbL = m + sd; rbR = m - sd;

        // Space (reverb)
        const float in = (sendL + sendR) * 0.15f;
        float wl = 0, wr = 0;
        for (auto& c : combL) wl += c.run (in, 0.84f, 0.25f);
        for (auto& c : combR) wr += c.run (in, 0.84f, 0.25f);
        for (auto& a : apL) wl = a.run (wl);
        for (auto& a : apR) wr = a.run (wr);

        float ol = (rbL + dL + wl) * vol, orr = (rbR + dR + wr) * vol;
        // Safety limiter: never above -1 dBFS
        const float pk = std::max (std::abs (ol), std::abs (orr));
        limEnv = std::max (pk, limEnv * (float) std::exp (-1.0 / (0.08 * sr)));
        if (limEnv > 0.89f) { const float gg = 0.89f / limEnv; ol *= gg; orr *= gg; }
        if (mono) left[i] = 0.5f * (ol + orr);
        else { left[i] = ol; right[i] = orr; }
    }
    const double relEnd = active ? rel1 : -1e9;
    posNow = active ? relEnd : -1.0;
    stateNow = ! active || relEnd < 0 ? 0 : (relEnd < L ? 1 : (relEnd < L + 4.0 ? 2 : 0));
}

//==============================================================================
void RollEngine::renderAudio (double rate, std::vector<float>& outL, std::vector<float>& outR) const
{
    RollEngine e;
    e.setRoll (getRoll()); e.setRollSound (getRollSound()); e.setParams (p);
    e.prepare (rate, 512);
    const auto r = getRoll();
    const double L = r ? r->lengthBeats : 32.0;
    const double beatSamples = 60.0 / std::max (20.0, p.bpm) * rate;
    const int total = (int) std::round ((L + 4.0) * beatSamples);
    outL.assign ((size_t) total, 0.0f); outR.assign ((size_t) total, 0.0f);
    for (int i = 0; i < total; i += 512)
    {
        const int m = std::min (512, total - i);
        e.processRel (outL.data() + i, outR.data() + i, m, true, i / beatSamples);
    }
}

std::vector<uint8_t> RollEngine::makeMidiFile() const
{
    constexpr int tpq = 960;
    const auto r = getRoll();
    struct E { int tick, on, note, vel; };
    std::vector<E> ev;
    if (r)
        for (int lane = 0; lane < kHitLanes; ++lane)
            for (auto& h : r->lanes[(size_t) lane])
            {
                int note = lane == rollPart ? 38 : lane == clapPart ? 39 : lane == kickPart ? 36 : 49;
                if (lane == rollPart && h.kind >= 2) note = std::array<int, 3> { 50, 47, 45 }[(size_t) (h.kind - 2)];
                const int t = (int) std::round (h.beat * tpq);
                ev.push_back ({ t, 1, note, h.vel }); ev.push_back ({ t + tpq / 16, 0, note, 0 });
            }
    std::sort (ev.begin(), ev.end(), [] (const E& a, const E& b) { return a.tick != b.tick ? a.tick < b.tick : a.on < b.on; });
    std::vector<uint8_t> trk;
    auto varlen = [&] (uint32_t v) { uint8_t buf[4]; int k = 0; buf[k++] = (uint8_t) (v & 0x7F); while ((v >>= 7) > 0) buf[k++] = (uint8_t) ((v & 0x7F) | 0x80); while (k > 0) trk.push_back (buf[--k]); };
    const uint32_t uspq = (uint32_t) std::round (60000000.0 / std::max (20.0, p.bpm));
    varlen (0); trk.insert (trk.end(), { 0xFF, 0x51, 0x03, (uint8_t) (uspq >> 16), (uint8_t) (uspq >> 8), (uint8_t) uspq });
    const char* nm = "PM90 Roll";
    varlen (0); trk.insert (trk.end(), { 0xFF, 0x03, (uint8_t) std::strlen (nm) }); trk.insert (trk.end(), nm, nm + std::strlen (nm));
    int last = 0;
    for (auto& e : ev) { varlen ((uint32_t) std::max (0, e.tick - last)); last = std::max (last, e.tick); trk.push_back ((uint8_t) ((e.on ? 0x90 : 0x80) | 9)); trk.push_back ((uint8_t) e.note); trk.push_back ((uint8_t) (e.on ? e.vel : 64)); }
    const int end = (int) std::round (((r ? r->lengthBeats : 32.0) + 4.0) * tpq);
    varlen ((uint32_t) std::max (0, end - last)); trk.insert (trk.end(), { 0xFF, 0x2F, 0x00 });
    std::vector<uint8_t> f = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (tpq >> 8), (uint8_t) tpq, 'M', 'T', 'r', 'k' };
    const uint32_t Ln = (uint32_t) trk.size();
    f.insert (f.end(), { (uint8_t) (Ln >> 24), (uint8_t) (Ln >> 16), (uint8_t) (Ln >> 8), (uint8_t) Ln });
    f.insert (f.end(), trk.begin(), trk.end());
    return f;
}
} // namespace pm
