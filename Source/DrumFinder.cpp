#include "DrumFinder.h"

namespace pm
{
namespace
{
    juce::StringArray tokens (const juce::String& s)
    {
        juce::StringArray t;
        juce::String cur;
        for (auto c : s.toLowerCase())
        {
            if (juce::CharacterFunctions::isLetterOrDigit (c)) cur += c;
            else { if (cur.isNotEmpty()) t.add (cur); cur.clear(); }
        }
        if (cur.isNotEmpty()) t.add (cur);
        return t;
    }
    bool any (const juce::StringArray& t, std::initializer_list<const char*> exact, std::initializer_list<const char*> part = {})
    {
        for (auto& w : t)
        {
            for (auto* e : exact) if (w == e) return true;
            for (auto* p : part) if (w.contains (p)) return true;
        }
        return false;
    }
    int classifyTokens (const juce::StringArray& t)
    {
        const bool hat = any (t, { "hh", "hat", "hats", "hihats" }, { "hihat", "hiha" });
        if (any (t, { "oh", "ohh", "ohat" }, { "openhat", "openhh" }) || (hat && any (t, { "open", "opn" }))) return openHat;
        if (hat || any (t, { "ch", "chh", "chat" }, { "closedhat", "closedhh" })) return closedHat;
        if (any (t, { "bd", "kik", "kck", "bassdrum" }, { "kick" })) return kick;
        if (any (t, { "sd", "sn", "snr" }, { "snare" })) return snare;
        if (any (t, { "clp", "snap", "snaps" }, { "clap" })) return clap;
        if (any (t, { "rim", "rims", "stick", "sidestick" }, { "rimshot" })) return rim;
        if (any (t, { "shk", "tamb", "maraca", "maracas" }, { "shaker", "tambourine" })) return shaker;
        if (any (t, { "tom", "toms", "floortom", "hitom", "lotom", "midtom" })) return tom;
        if (any (t, { "ride", "cym", "splash", "china" }, { "crash", "cymbal" })) return crash;
        if (any (t, { "conga", "congas", "bongo", "bongos", "cowbell", "clave", "claves", "block", "timbale", "timbales" }, { "perc" })) return perc;
        return -1;
    }
}

int DrumFinder::classify (const juce::File& f)
{
    const auto ext = f.getFileExtension().toLowerCase();
    if (! (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".mp3" || ext == ".ogg")) return -1;
    const auto nameTok = tokens (f.getFileNameWithoutExtension());
    const auto dirTok = tokens (f.getParentDirectory().getFileName() + " " + f.getParentDirectory().getParentDirectory().getFileName());
    // Loops and full beats aren't one-shots
    if (any (nameTok, { "loop", "loops", "beat", "beats", "groove", "fill", "fills", "bpm", "full" }) || any (dirTok, { "loop", "loops" })) return -1;
    for (auto& w : nameTok) if (w.endsWith ("bpm") && w.length() > 3 && w.substring (0, w.length() - 3).containsOnly ("0123456789")) return -1;
    const int byName = classifyTokens (nameTok);
    return byName >= 0 ? byName : classifyTokens (dirTok);
}

juce::File DrumFinder::spliceFolder()
{
    const auto docs = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    const auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory);
    for (auto& f : { docs.getChildFile ("Splice/Samples"), docs.getChildFile ("Splice"), home.getChildFile ("Splice/sounds"),
                     home.getChildFile ("Splice/Samples"), home.getChildFile ("Splice") })
        if (f.isDirectory()) return f;
    return {};
}

void DrumFinder::scan (const juce::File& f)
{
    stopThread (4000);
    { const juce::ScopedLock sl (lock); folder = f; for (auto& a : found) a.clear(); }
    checked = 0;
    startThread();
}

void DrumFinder::run()
{
    const auto root = getFolder();
    std::array<juce::Array<juce::File>, kLanes> local;
    for (const auto& entry : juce::RangedDirectoryIterator (root, true, "*", juce::File::findFiles))
    {
        if (threadShouldExit()) return;
        const auto file = entry.getFile();
        const int lane = classify (file);
        if (lane >= 0) local[(size_t) lane].add (file);
        if ((++checked % 500) == 0)
        {
            const juce::ScopedLock sl (lock);
            for (int l = 0; l < kLanes; ++l) found[(size_t) l] = local[(size_t) l];
        }
    }
    const juce::ScopedLock sl (lock);
    for (int l = 0; l < kLanes; ++l) found[(size_t) l] = local[(size_t) l];
}
} // namespace pm
