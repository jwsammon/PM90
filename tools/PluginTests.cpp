// PM90 plugin-level tests + screenshot
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>

static int failures = 0;
static void check (bool ok, const juce::String& what)
{ std::cout << (ok ? "  PASS  " : "  FAIL  ") << what << "\n"; if (! ok) ++failures; }
static void setP (PM90AudioProcessor& p, const juce::String& id, float v)
{ auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); }
static void pump (int ms = 150) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct FakeHost : juce::AudioPlayHead
{
    double ppq = 0, bpm = 128; bool playing = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setIsPlaying (playing); p.setPpqPosition (ppq); return p; }
};

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double sr = 44100; const int bs = 256;
    PM90AudioProcessor proc; FakeHost host; proc.setPlayHead (&host);
    proc.setPlayConfigDetails (0, 2, sr, bs); proc.prepareToPlay (sr, bs);
    const double bps = 128.0 / 60.0 / sr;

    auto play = [&] (double from, double to, juce::MidiBuffer first = {})
    {
        std::vector<float> out; host.ppq = from; proc.prepareToPlay (sr, bs);   // clear tails from the last run
        juce::AudioBuffer<float> b (2, bs);
        bool firstBlock = true;
        while (host.ppq < to)
        {
            juce::MidiBuffer m = firstBlock ? first : juce::MidiBuffer(); firstBlock = false;
            proc.processBlock (b, m);
            for (int i = 0; i < bs; ++i) out.push_back (b.getSample (0, i));
            if (host.playing) host.ppq += bs * bps; else host.ppq += bs * bps;   // the test still counts time when "stopped"
        }
        return out;
    };
    auto firstAbove = [] (const std::vector<float>& x, int from, float thr) { for (int i = from; i < (int) x.size(); ++i) if (std::abs (x[(size_t) i]) > thr) return i; return -1; };

    // 1. Default: Tech House, drop at bar 17 -> roll from bar 9, kick + crash on bar 17
    {
        auto out = play (28.0, 68.0);
        const int s = firstAbove (out, 0, 0.02f);
        // drop check: only the crash on (it hits on the drop alone)
        for (int q : { 0, 1, 2, 4 }) setP (proc, "p" + juce::String (q) + "mute", 1);
        auto out2 = play (28.0, 68.0);
        const int d = firstAbove (out2, 0, 0.02f);
        for (int q : { 0, 1, 2, 4 }) setP (proc, "p" + juce::String (q) + "mute", 0);
        std::cout << "    roll starts at beat " << 28.0 + s * bps << ", drop at beat " << 28.0 + d * bps << "\n";
        check (std::abs (28.0 + s * bps - 32.0) < 3 * bps && std::abs (28.0 + d * bps - 64.0) < 3 * bps, "drop at bar 17: roll from bar 9, kick + crash exactly on bar 17");
    }
    // 2. Style: Big Room sets everything
    {
        proc.applyStyle (4); pump();
        const auto r = proc.getRoll();
        check (r->lengthBeats == 32 && r->lanes[pm::kickPart].size() > 10 && (int) proc.apvts.getRawParameterValue ("pitchrise")->load() == 12, "BIG ROOM style: 8 bars, kick roll, +12 pitch rise");
    }
    // 3. Locks: lock the roll, RANDOM keeps it
    {
        const auto before = proc.getRoll()->lanes[pm::rollPart];
        const int sr0 = (int) proc.apvts.getRawParameterValue ("startrate")->load();
        proc.setLocked (pm::rollPart, true);
        for (int k = 0; k < 5; ++k) proc.randomise();
        pump();
        check (proc.getRoll()->lanes[pm::rollPart] == before && (int) proc.apvts.getRawParameterValue ("startrate")->load() == sr0, "LOCK: RANDOM leaves the locked roll alone");
        proc.setLocked (pm::rollPart, false);
    }
    // 4. Grid edit, save and reopen
    {
        auto r = *proc.getRoll(); r.lanes[pm::crashPart].push_back ({ 16.0, 99, 0 }); proc.setRoll (r);
        juce::MemoryBlock mb; proc.getStateInformation (mb);
        PM90AudioProcessor p2; p2.setPlayConfigDetails (0, 2, sr, bs); p2.prepareToPlay (sr, bs);
        p2.setStateInformation (mb.getData(), (int) mb.getSize()); pump();
        check (*p2.getRoll() == *proc.getRoll(), "your grid edits are saved with the project");
        auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("test.pm90");
        proc.savePreset (f);
        PM90AudioProcessor p3; p3.loadPreset (f); pump();
        check (*p3.getRoll() == *proc.getRoll() && (int) p3.apvts.getRawParameterValue ("style")->load() == (int) proc.apvts.getRawParameterValue ("style")->load(), "SAVE / LOAD PRESET");
    }
    // 5. MIDI NOTE mode
    {
        proc.applyStyle (0); setP (proc, "length", 2); pump(); setP (proc, "trigger", 1); pump();
        juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        auto out = play (100.0, 110.0, m);
        const int s = firstAbove (out, 0, 0.02f);
        for (int q : { 0, 1, 2, 4 }) setP (proc, "p" + juce::String (q) + "mute", 1);
        auto out2 = play (100.0, 110.0, m);
        const int d = firstAbove (out2, 0, 0.02f);
        for (int q : { 0, 1, 2, 4 }) setP (proc, "p" + juce::String (q) + "mute", 0);
        std::cout << "    note at beat 100: roll starts +" << s * bps << " beats, drop +" << d * bps << " beats\n";
        check (s >= 0 && s * bps < 0.01 && std::abs (d * bps - 8.0) < 3 * bps, "MIDI NOTE: roll starts on the note, drop 2 bars later");
        setP (proc, "trigger", 0);
    }
    // 6. AUDITION with Ableton stopped
    {
        host.playing = false; proc.audition();
        auto out = play (0, 12);
        float pk = 0; for (float v : out) pk = std::max (pk, std::abs (v));
        check (pk > 0.2f, "AUDITION plays the roll with Ableton stopped");
        host.playing = true;
    }
    // 7. Drag-out files
    {
        const auto a = proc.writeAudioFile(), m = proc.writeMidiFile();
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (a));
        juce::FileInputStream in (m); juce::MidiFile mf;
        const double L = proc.getRoll()->lengthBeats;
        check (rd && rd->lengthInSamples == (juce::int64) std::round ((L + 4.0) * 60.0 / 128.0 * sr) && mf.readFrom (in), "DRAG AUDIO / DRAG MIDI files made");
    }

    // Screenshot (Tech House, 8 bars, mid-roll)
    proc.applyStyle (0); pump();
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setVisible (true);
    play (44.0, 46.0); pump (300);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    juce::File out ("/home/claude/PM90_screenshot.png"); out.deleteFile();
    juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);

    std::cout << (failures == 0 ? "\nALL TESTS PASSED\n" : "\nFAILURES: " + std::to_string (failures) + "\n");
    return failures == 0 ? 0 : 1;
}
