#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    const char* genIds[] = { "length", "startrate", "endrate", "shape", "curve", "velstart", "velend", "swing", "triplets", "kick", "crash", "clap", "endfill", "barfills" };
    juce::String pid (int part, const char* what) { return "p" + juce::String (part) + what; }
}

PM90AudioProcessor::PM90AudioProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PM90", createLayout())
{
    formats.registerBasicFormats();
    for (auto* id : genIds) apvts.addParameterListener (id, this);
    apvts.addParameterListener ("sound", this);
    regenerate (false);
}

PM90AudioProcessor::~PM90AudioProcessor()
{
    cancelPendingUpdate();
    for (auto* id : genIds) apvts.removeParameterListener (id, this);
    apvts.removeParameterListener ("sound", this);
}

juce::AudioProcessorValueTreeState::ParameterLayout PM90AudioProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    StringArray styles, rates, sounds, fills;
    for (int i = 0; i < pm::kNumStyles; ++i) styles.add (pm::rollStyle (i).name);
    for (int i = 0; i < pm::kNumRates; ++i) rates.add (pm::rateName (i));
    for (int i = 0; i < pm::kNumRollSounds; ++i) sounds.add (pm::rollSoundName (i));
    for (int i = 0; i < pm::numEndFills; ++i) fills.add (pm::endFillName (i));
    auto pct = [] (float v, int) { return String ((int) std::round (v)) + " %"; };
    auto st  = [] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " st"; };
    auto dbs = [] (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; };
    const auto& d = pm::rollStyle (0);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", styles, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "trigger", 1 }, "Trigger", StringArray { "Drop at bar", "MIDI note" }, 0));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "dropbar", 1 }, "Drop At Bar", 2, 999, 17));
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { "length", 1 }, "Length (bars)", 1, 16, d.rp.lengthBars));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "startrate", 1 }, "Start Rate", rates, d.rp.startRate));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "endrate", 1 }, "End Rate", rates, d.rp.endRate));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, "Rate Shape", StringArray { "Steps", "Smooth" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "curve", 1 }, "Curve", NormalisableRange<float> (-100, 100, 1), 0,
                AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < -0.5f ? "Late " + String ((int) -v) : (v > 0.5f ? "Early " + String ((int) v) : String ("Even")); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "velstart", 1 }, "Velocity Start", NormalisableRange<float> (5, 100, 1), d.rp.velStart * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "velend", 1 }, "Velocity End", NormalisableRange<float> (5, 100, 1), d.rp.velEnd * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "swing", 1 }, "Swing", NormalisableRange<float> (50, 75, 1), d.rp.swing, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "triplets", 1 }, "Triplets", d.rp.triplets));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitchrise", 1 }, "Pitch Rise", NormalisableRange<float> (0, 24, 0.5f), d.pitchRise, AudioParameterFloatAttributes().withStringFromValueFunction (st)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "filter", 1 }, "Filter Sweep", NormalisableRange<float> (0, 100, 1), d.filterSweep * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "space", 1 }, "Space", NormalisableRange<float> (0, 100, 1), d.space * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width", NormalisableRange<float> (0, 200, 1), d.width * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "riser", 1 }, "Riser", NormalisableRange<float> (0, 100, 1), d.riser * 100, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "kick", 1 }, "Kick", StringArray { "Off", "Out and back", "Kick roll" }, d.rp.kickMode));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "crash", 1 }, "Crash On Drop", d.rp.crash));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "clap", 1 }, "Clap Layer", d.rp.clap));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "endfill", 1 }, "End Fill", fills, d.rp.endFill));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "barfills", 1 }, "Bar Fills", d.rp.barFills));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "sound", 1 }, "Roll Sound", sounds, d.rollSound));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (-24, 6, 0.1f), 0, AudioParameterFloatAttributes().withStringFromValueFunction (dbs)));
    for (int p = 0; p < pm::numParts; ++p)
    {
        const String n = String (pm::partName (p)).toLowerCase(); const String nice = n.substring (0, 1).toUpperCase() + n.substring (1);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p, "lvl"), 1 }, nice + " Level", NormalisableRange<float> (-24, 6, 0.1f), 0, AudioParameterFloatAttributes().withStringFromValueFunction (dbs)));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p, "tune"), 1 }, nice + " Tune", NormalisableRange<float> (-12, 12, 0.1f), 0, AudioParameterFloatAttributes().withStringFromValueFunction (st)));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p, "pan"), 1 }, nice + " Pan", NormalisableRange<float> (-100, 100, 1), 0,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return std::abs (v) < 0.5f ? String ("C") : String ((int) std::abs (v)) + (v < 0 ? " L" : " R"); })));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p, "drive"), 1 }, nice + " Drive", NormalisableRange<float> (0, 100, 1), 0, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid (p, "space"), 1 }, nice + " Space", NormalisableRange<float> (0, 100, 1), 0, AudioParameterFloatAttributes().withStringFromValueFunction (pct)));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid (p, "mute"), 1 }, nice + " Mute", false));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid (p, "solo"), 1 }, nice + " Solo", false));
    }
    return layout;
}

bool PM90AudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void PM90AudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock) { rate = sampleRate; engine.prepare (sampleRate, samplesPerBlock); }

pm::RollParams PM90AudioProcessor::rollParams() const
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    pm::RollParams rp;
    rp.lengthBars = (int) get ("length"); rp.startRate = (int) get ("startrate"); rp.endRate = (int) get ("endrate");
    rp.smooth = (int) get ("shape") == 1; rp.curve = get ("curve") / 100.0f;
    rp.velStart = get ("velstart") / 100.0f; rp.velEnd = get ("velend") / 100.0f; rp.swing = get ("swing");
    rp.triplets = get ("triplets") > 0.5f; rp.kickMode = (int) get ("kick"); rp.crash = get ("crash") > 0.5f;
    rp.clap = get ("clap") > 0.5f; rp.endFill = (int) get ("endfill"); rp.barFills = get ("barfills") > 0.5f;
    rp.kickRollFrom = (int) get ("style") == 4 || (int) get ("style") == 5 ? 0.5f : 0.75f;
    return rp;
}

pm::EngineParams PM90AudioProcessor::currentParams() const
{
    auto get = [this] (const juce::String& id) { return apvts.getRawParameterValue (id)->load(); };
    pm::EngineParams p;
    p.trigger = (int) get ("trigger"); p.dropBar = (int) get ("dropbar"); p.bpm = bpm.load();
    p.pitchRise = get ("pitchrise"); p.filterSweep = get ("filter") / 100.0f; p.space = get ("space") / 100.0f;
    p.width = get ("width") / 100.0f; p.riser = get ("riser") / 100.0f; p.volumeDb = get ("volume");
    for (int i = 0; i < pm::numParts; ++i)
    {
        auto& ps = p.parts[(size_t) i];
        ps.levelDb = get (pid (i, "lvl")); ps.tune = get (pid (i, "tune")); ps.pan = get (pid (i, "pan")) / 100.0f;
        ps.drive = get (pid (i, "drive")) / 100.0f; ps.space = get (pid (i, "space")) / 100.0f;
        ps.mute = get (pid (i, "mute")) > 0.5f; ps.solo = get (pid (i, "solo")) > 0.5f;
    }
    return p;
}

void PM90AudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    double ppq = 0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) if (*b > 20.0 && *b < 400.0) bpm = *b;
            playing = pos->getIsPlaying();
            if (auto q = pos->getPpqPosition()) ppq = *q;
        }
    std::vector<pm::NoteOn> notes;
    for (const auto m : midi) if (m.getMessage().isNoteOn()) notes.push_back ({ m.samplePosition });
    engine.setParams (currentParams());
    engine.setPosition (playing, ppq);
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : l;
    engine.process (l, r, n, notes);
}

//==============================================================================
void PM90AudioProcessor::setP (const juce::String& id, float v)
{
    if (auto* prm = apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (v)); prm->endChangeGesture(); }
}

void PM90AudioProcessor::parameterChanged (const juce::String& id, float)
{
    if (restoring) return;
    if (id == "sound") { sampleFile = juce::File(); apvts.state.removeProperty ("sample", nullptr); }
    needRegen = true;
    if (! applying) triggerAsyncUpdate();
}

void PM90AudioProcessor::handleAsyncUpdate()
{
    if (needRegen.exchange (false)) regenerate (true);
}

void PM90AudioProcessor::regenerate (bool keepLocked)
{
    auto old = engine.getRoll();
    auto r = std::make_shared<pm::Roll> (pm::writeRoll (rollParams(), rng));
    if (keepLocked && old && old->lengthBeats == r->lengthBeats)
        for (int lane = 0; lane < pm::kHitLanes; ++lane)
            if (locks[(size_t) lane]) r->lanes[(size_t) lane] = old->lanes[(size_t) lane];
    engine.setRoll (r);
    if (sampleFile == juce::File())
        engine.setRollSound (pm::makeRollSound ((int) apvts.getRawParameterValue ("sound")->load()));
    storeRoll();
}

void PM90AudioProcessor::setRoll (const pm::Roll& r)
{
    auto c = std::make_shared<pm::Roll> (r); c->sortLanes();
    engine.setRoll (c); storeRoll();
}

void PM90AudioProcessor::newRoll() { regenerate (true); }

void PM90AudioProcessor::applyStyle (int style)
{
    const auto& d = pm::rollStyle (style);
    applying = true;
    if (! locks[pm::rollPart])
    {
        setP ("length", (float) d.rp.lengthBars); setP ("startrate", (float) d.rp.startRate); setP ("endrate", (float) d.rp.endRate);
        setP ("shape", d.rp.smooth ? 1.0f : 0.0f); setP ("curve", d.rp.curve * 100.0f); setP ("velstart", d.rp.velStart * 100.0f);
        setP ("velend", d.rp.velEnd * 100.0f); setP ("swing", d.rp.swing); setP ("triplets", d.rp.triplets ? 1.0f : 0.0f);
        setP ("endfill", (float) d.rp.endFill); setP ("barfills", d.rp.barFills ? 1.0f : 0.0f); setP ("sound", (float) d.rollSound);
        setP ("pitchrise", d.pitchRise); setP ("filter", d.filterSweep * 100.0f); setP ("space", d.space * 100.0f); setP ("width", d.width * 100.0f);
    }
    if (! locks[pm::clapPart]) setP ("clap", d.rp.clap ? 1.0f : 0.0f);
    if (! locks[pm::kickPart]) setP ("kick", (float) d.rp.kickMode);
    if (! locks[pm::crashPart]) setP ("crash", d.rp.crash ? 1.0f : 0.0f);
    if (! locks[pm::riserPart]) setP ("riser", d.riser * 100.0f);
    applying = false;
    needRegen = false;
    regenerate (true);
}

void PM90AudioProcessor::randomise (int part)
{
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    auto doPart = [&] (int pp) { return part < 0 ? ! locks[(size_t) pp] : part == pp; };
    applying = true;
    if (doPart (pm::rollPart))
    {
        setP ("startrate", (float) (u (rng) < 0.5f ? 1 : 3));
        const int ends[] = { 5, 6, 7, 8, 9 }; setP ("endrate", (float) ends[(int) (u (rng) * 4.99f)]);
        setP ("shape", u (rng) < 0.3f ? 1.0f : 0.0f); setP ("curve", (u (rng) - 0.5f) * 100.0f);
        const float pr[] = { 0, 0, 3, 5, 7, 12 }; setP ("pitchrise", pr[(int) (u (rng) * 5.99f)]);
        setP ("endfill", (float) (int) (u (rng) * 4.99f)); setP ("barfills", u (rng) < 0.3f ? 1.0f : 0.0f);
        setP ("filter", u (rng) * 70.0f);
    }
    if (doPart (pm::clapPart)) setP ("clap", u (rng) < 0.4f ? 1.0f : 0.0f);
    if (doPart (pm::kickPart)) setP ("kick", (float) (u (rng) < 0.65f ? pm::kickOutBack : (u (rng) < 0.7f ? pm::kickRoll : pm::kickOff)));
    if (doPart (pm::crashPart)) setP ("crash", u (rng) < 0.8f ? 1.0f : 0.0f);
    if (doPart (pm::riserPart)) setP ("riser", u (rng) * 100.0f);
    applying = false;
    needRegen = false;
    regenerate (part < 0);
}

void PM90AudioProcessor::storeRoll()
{
    auto r = engine.getRoll(); if (! r) return;
    juce::String s; s << r->lengthBeats << "|";
    for (int lane = 0; lane < pm::kHitLanes; ++lane)
    {
        for (auto& h : r->lanes[(size_t) lane]) s << juce::String (h.beat, 5) << ":" << (int) h.vel << ":" << (int) h.kind << ",";
        s << "|";
    }
    apvts.state.setProperty ("roll", s, nullptr);
}

void PM90AudioProcessor::storeLocks()
{
    juce::String s; for (bool b : locks) s << (b ? "1" : "0");
    apvts.state.setProperty ("locks", s, nullptr);
}

//==============================================================================
bool PM90AudioProcessor::loadSample (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> rd (formats.createReaderFor (f));
    if (rd == nullptr || rd->lengthInSamples < 2) return false;
    const int len = (int) std::min<juce::int64> (rd->lengthInSamples, (juce::int64) (4.0 * rd->sampleRate));
    juce::AudioBuffer<float> b ((int) std::max (1u, std::min (2u, rd->numChannels)), len);
    rd->read (&b, 0, len, 0, true, true);
    auto s = std::make_shared<pm::Sample>(); s->sampleRate = rd->sampleRate; s->builtIn = false; s->name = f.getFileNameWithoutExtension().toStdString();
    s->l.assign (b.getReadPointer (0), b.getReadPointer (0) + len);
    if (b.getNumChannels() > 1) s->r.assign (b.getReadPointer (1), b.getReadPointer (1) + len);
    engine.setRollSound (s);
    sampleFile = f;
    apvts.state.setProperty ("sample", f.getFullPathName(), nullptr);
    return true;
}

void PM90AudioProcessor::stepSound (int dir)
{
    // Built-in sounds first, then your own snares, claps and percs from Drum Finder
    juce::Array<juce::File> mine;
    for (int lane : { pm::snare, pm::clap, pm::rim, pm::perc }) mine.addArray (finder.sounds (lane));
    const int total = pm::kNumRollSounds + mine.size();
    soundIndex = ((soundIndex + dir) % total + total) % total;
    if (soundIndex < pm::kNumRollSounds) { setP ("sound", (float) soundIndex); sampleFile = juce::File(); engine.setRollSound (pm::makeRollSound (soundIndex)); }
    else loadSample (mine[soundIndex - pm::kNumRollSounds]);
}

juce::File PM90AudioProcessor::writeAudioFile()
{
    engine.setParams (currentParams());
    std::vector<float> L, R; engine.renderAudio (rate, L, R);
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PM90 " + juce::String (pm::rollStyle ((int) apvts.getRawParameterValue ("style")->load()).name).replace ("/", "-")
                                                                                     + " roll " + juce::String ((int) std::round (bpm.load())) + " BPM.wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
    if (os == nullptr) return {};
    auto w = wav.createWriterFor (os, juce::AudioFormatWriterOptions().withSampleRate (rate).withNumChannels (2).withBitsPerSample (24));
    if (w == nullptr) return {};
    const float* ch[2] = { L.data(), R.data() };
    w->writeFromFloatArrays (ch, 2, (int) L.size());
    return f;
}

juce::File PM90AudioProcessor::writeMidiFile()
{
    engine.setParams (currentParams());
    const auto bytes = engine.makeMidiFile();
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("PM90 roll " + juce::String ((int) std::round (bpm.load())) + " BPM.mid");
    f.replaceWithData (bytes.data(), bytes.size());
    return f;
}

bool PM90AudioProcessor::savePreset (const juce::File& f)
{
    juce::MemoryBlock mb; getStateInformation (mb);
    return f.replaceWithData (mb.getData(), mb.getSize());
}
bool PM90AudioProcessor::loadPreset (const juce::File& f)
{
    juce::MemoryBlock mb; if (! f.loadFileAsData (mb)) return false;
    setStateInformation (mb.getData(), (int) mb.getSize()); return true;
}

void PM90AudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    storeRoll(); storeLocks();
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, destData);
}

void PM90AudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    restoring = true;
    apvts.replaceState (juce::ValueTree::fromXml (*xml));
    restoring = false;
    cancelPendingUpdate(); needRegen = false;
    auto& st = apvts.state;
    const auto lk = st.getProperty ("locks").toString();
    for (int i = 0; i < pm::numParts; ++i) locks[(size_t) i] = lk.length() > i && lk[i] == '1';
    sampleFile = juce::File();
    const juce::File sf (st.getProperty ("sample").toString());
    if (sf.existsAsFile()) loadSample (sf); else engine.setRollSound (pm::makeRollSound ((int) apvts.getRawParameterValue ("sound")->load()));
    // the roll itself (including your edits)
    juce::StringArray parts; parts.addTokens (st.getProperty ("roll").toString(), "|", "");
    if (parts.size() >= 1 + pm::kHitLanes)
    {
        pm::Roll r; r.lengthBeats = parts[0].getDoubleValue();
        for (int lane = 0; lane < pm::kHitLanes; ++lane)
        {
            juce::StringArray hs; hs.addTokens (parts[lane + 1], ",", "");
            for (auto& h : hs) { juce::StringArray f; f.addTokens (h, ":", ""); if (f.size() == 3) r.lanes[(size_t) lane].push_back ({ f[0].getDoubleValue(), (uint8_t) f[1].getIntValue(), (uint8_t) f[2].getIntValue() }); }
        }
        if (r.lengthBeats > 0) engine.setRoll (std::make_shared<pm::Roll> (r));
    }
    else regenerate (false);
    const juce::File ff (st.getProperty ("finder").toString());
    if (ff.isDirectory()) finder.scan (ff);
}

juce::AudioProcessorEditor* PM90AudioProcessor::createEditor() { return new PM90AudioProcessorEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PM90AudioProcessor(); }
