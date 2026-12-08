#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const char* knobIds[]   = { "curve", "velstart", "velend", "swing", "pitchrise", "filter", "space", "width", "riser", "volume" };
    const char* knobNames[] = { "CURVE", "VEL START", "VEL END", "SWING", "PITCH RISE", "FILTER SWEEP", "SPACE", "WIDTH", "RISER", "VOLUME" };
    const char* partKnobIds[]   = { "lvl", "tune", "pan", "drive", "space" };
    const char* partKnobNames[] = { "LEVEL", "TUNE", "PAN", "DRIVE", "SPACE" };
}

namespace pm
{
PMLookAndFeel::PMLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, panel);
    setColour (juce::ComboBox::outlineColourId, yellow.withAlpha (0.6f));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::arrowColourId, yellow);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0d0d0d));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, yellow);
    setColour (juce::PopupMenu::highlightedTextColourId, black);
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    setColour (juce::ToggleButton::tickColourId, yellow);
    setColour (juce::ToggleButton::tickDisabledColourId, grey);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1e1e1e));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
}

void PMLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                      float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (6.0f);
    const float r = std::min (bounds.getWidth(), bounds.getHeight()) / 2.0f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r - 4, r - 4, 0.0f, start, end, true);
    g.setColour (juce::Colour (0xff2a2a2a));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float from = bipolar ? (start + end) / 2.0f : start;
    val.addCentredArc (c.x, c.y, r - 4, r - 4, 0.0f, std::min (from, angle), std::max (from, angle), true);
    g.setColour (yellow);
    g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xff1c1c1c));
    g.fillEllipse (juce::Rectangle<float> (r * 1.3f, r * 1.3f).withCentre (c));
    juce::Path ptr;
    ptr.addRoundedRectangle (-1.5f, -r * 0.62f, 3.0f, r * 0.34f, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c));
}

void PMLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    juce::Colour fill = on ? yellow : juce::Colour (0xff1c1c1c);
    if (down) fill = fill.darker (0.25f); else if (over) fill = fill.brighter (0.12f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.0f);
    if (! on) { g.setColour (yellow.withAlpha (0.45f)); g.drawRoundedRectangle (r, 5.0f, 1.2f); }
    b.setColour (juce::TextButton::textColourOffId, on ? black : juce::Colours::white);
    b.setColour (juce::TextButton::textColourOnId, black);
}

juce::Font PMLookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::Font (juce::FontOptions (std::min (18.0f, h * 0.42f), juce::Font::bold));
}

//==============================================================================
float RollGrid::xOf (double beat) const
{
    const auto r = proc.getRoll(); const double L = r ? r->lengthBeats : 32.0;
    return 4.0f + (float) (beat / (L + 2.0)) * (float) (getWidth() - 8);
}
double RollGrid::beatOf (float x) const
{
    const auto r = proc.getRoll(); const double L = r ? r->lengthBeats : 32.0;
    return (double) (x - 4.0f) / (double) (getWidth() - 8) * (L + 2.0);
}

void RollGrid::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff0a0a0a)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
    const auto rp = proc.getRoll(); if (! rp) return;
    const auto& r = editing ? edit : *rp;
    const double L = r.lengthBeats;
    const int dropBar = (int) proc.apvts.getRawParameterValue ("dropbar")->load();
    const bool dropMode = (int) proc.apvts.getRawParameterValue ("trigger")->load() == 0;
    const int bars = (int) std::round (L / 4.0);
    // bars
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    for (int b = 0; b <= bars; ++b)
    {
        const float x = xOf (b * 4.0);
        g.setColour (b == bars ? yellow : juce::Colour (0xff2a2a2a));
        g.drawVerticalLine ((int) x, (float) headH, (float) getHeight());
        for (int q = 1; q < 4 && b < bars; ++q) { g.setColour (juce::Colour (0xff181818)); g.drawVerticalLine ((int) xOf (b * 4.0 + q), (float) headH, (float) getHeight()); }
        if (b < bars || true)
        {
            const juce::String t = b == bars ? "DROP  " + (dropMode ? juce::String ("bar ") + juce::String (dropBar) : juce::String())
                                             : (dropMode ? juce::String (dropBar - bars + b) : juce::String (b + 1));
            g.setColour (b == bars ? yellow : grey);
            if (b == bars) g.drawText (t.trim(), (int) x - 124, 3, 120, 16, juce::Justification::right);
            else g.drawText (t, (int) x + 3, 3, 120, 16, juce::Justification::left);
        }
    }
    // lanes
    for (int lane = 0; lane < pm::numParts; ++lane)
    {
        const float y = (float) (headH + lane * laneH);
        g.setColour (juce::Colour (0xff141414)); g.drawHorizontalLine ((int) (y + laneH), 0.0f, (float) getWidth());
        if (lane == pm::riserPart)
        {
            const float amt = proc.apvts.getRawParameterValue ("riser")->load() / 100.0f;
            if (amt > 0.001f)
            {
                juce::Path pth; pth.startNewSubPath (xOf (0), y + laneH - 4);
                for (int k = 0; k <= 60; ++k) { const double x = k / 60.0; pth.lineTo (xOf (x * L), y + laneH - 4 - (float) std::pow (x, 1.3) * amt * (laneH - 10)); }
                pth.lineTo (xOf (L), y + laneH - 4); pth.closeSubPath();
                g.setColour (yellow.withAlpha (0.45f)); g.fillPath (pth);
            }
            continue;
        }
        for (auto& h : r.lanes[(size_t) lane])
        {
            const float x = xOf (h.beat), hh = (float) (laneH - 10) * (float) h.vel / 127.0f;
            g.setColour (h.kind == 1 ? juce::Colours::white : (h.kind >= 2 ? juce::Colour (0xffffa000) : yellow));
            g.fillRect (x - 1.0f, y + laneH - 4 - hh, 3.0f, hh);
        }
    }
    // playhead
    const double pos = proc.getPositionBeats();
    if (pos >= 0.0 && pos <= L + 2.0) { g.setColour (juce::Colours::white); g.drawVerticalLine ((int) xOf (pos), (float) headH, (float) getHeight()); }
}

void RollGrid::mouseDown (const juce::MouseEvent& e)
{
    const auto rp = proc.getRoll(); if (! rp) return;
    const int lane = ((int) e.position.y - headH) / laneH;
    if (lane < 0 || lane >= pm::kHitLanes) return;
    edit = *rp; editing = true; dragLane = lane; downY = e.position.y;
    auto& v = edit.lanes[(size_t) lane];
    // grab a hit near the mouse
    for (size_t i = 0; i < v.size(); ++i)
        if (std::abs (xOf (v[i].beat) - e.position.x) < 5.0f)
        {
            if (e.mods.isPopupMenu()) { v.erase (v.begin() + (long) i); proc.setRoll (edit); editing = false; dragLane = -1; repaint(); return; }
            dragIdx = i; downVel = v[i].vel; return;
        }
    if (e.mods.isPopupMenu()) { editing = false; dragLane = -1; return; }
    // or add a new one (on the 1/32 grid)
    const double b = juce::jlimit (0.0, edit.lengthBeats, std::round (beatOf (e.position.x) * 8.0) / 8.0);
    v.push_back ({ b, 100, 0 }); dragIdx = v.size() - 1; downVel = 100;
    repaint();
}

void RollGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (! editing || dragLane < 0) return;
    auto& h = edit.lanes[(size_t) dragLane][dragIdx];
    double b = beatOf (e.position.x);
    if (! e.mods.isShiftDown()) b = std::round (b * 8.0) / 8.0;
    if (std::abs (e.position.y - downY) > std::abs ((float) e.getDistanceFromDragStartX()))
        h.vel = (uint8_t) juce::jlimit (1, 127, downVel + (int) ((downY - e.position.y) * 2.0f));
    else h.beat = juce::jlimit (0.0, edit.lengthBeats, b);
    repaint();
}

void RollGrid::mouseUp (const juce::MouseEvent&)
{
    if (editing) proc.setRoll (edit);
    editing = false; dragLane = -1; repaint();
}

//==============================================================================
void DragOut::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff1e1e1e)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (yellow); g.drawRoundedRectangle (r, 5.0f, 1.5f);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (busy ? "DROP IT IN ABLETON" : text, getLocalBounds(), juce::Justification::centred);
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (busy || e.getDistanceFromDragStart() < 6) return;
    busy = true; repaint();
    const auto f = make();
    if (f.existsAsFile())
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this, [this] { busy = false; repaint(); });
    else busy = false;
}
} // namespace pm

//==============================================================================
juce::Label& PM90AudioProcessorEditor::label (const juce::String& t)
{
    auto* l = labels.add (new juce::Label());
    l->setText (t, juce::dontSendNotification);
    l->setFont (juce::FontOptions (12.0f, juce::Font::bold));
    l->setColour (juce::Label::textColourId, pm::grey);
    addAndMakeVisible (l);
    return *l;
}

PM90AudioProcessorEditor::PM90AudioProcessorEditor (PM90AudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p), grid (p),
      dragAudio ("DRAG AUDIO", [this] { return proc.writeAudioFile(); }),
      dragMidi ("DRAG MIDI", [this] { return proc.writeMidiFile(); })
{
    setLookAndFeel (&lnf);
    logo = juce::ImageCache::getFromMemory (BinaryData::pianoman_logo_png, BinaryData::pianoman_logo_pngSize);

    auto fill = [] (juce::ComboBox& cb, juce::AudioParameterChoice* prm) { for (int i = 0; i < prm->choices.size(); ++i) cb.addItem (prm->choices[i], i + 1); };
    auto choice = [this] (const char* id) { return dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)); };
    fill (styleBox, choice ("style")); fill (startBox, choice ("startrate")); fill (endBox, choice ("endrate"));
    fill (fillBox, choice ("endfill")); fill (kickBox, choice ("kick")); fill (soundBox, choice ("sound"));
    for (int b = 1; b <= 16; ++b) lengthBox.addItem (juce::String (b) + (b == 1 ? " bar" : " bars"), b);
    styleAtt = std::make_unique<CA> (proc.apvts, "style", styleBox);
    styleBox.onChange = [this] { proc.applyStyle (styleBox.getSelectedItemIndex()); };
    lengthBox.setSelectedId ((int) proc.apvts.getRawParameterValue ("length")->load(), juce::dontSendNotification);
    lengthBox.onChange = [this] { if (auto* prm = proc.apvts.getParameter ("length")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) lengthBox.getSelectedId())); };
    startAtt = std::make_unique<CA> (proc.apvts, "startrate", startBox);
    endAtt = std::make_unique<CA> (proc.apvts, "endrate", endBox);
    fillAtt = std::make_unique<CA> (proc.apvts, "endfill", fillBox);
    kickAtt = std::make_unique<CA> (proc.apvts, "kick", kickBox);
    soundAtt = std::make_unique<CA> (proc.apvts, "sound", soundBox);
    for (auto* c : { &styleBox, &lengthBox, &startBox, &endBox, &fillBox, &kickBox, &soundBox }) addAndMakeVisible (c);

    newBtn.setTooltip ("Writes the roll again (locked parts stay).");
    newBtn.onClick = [this] { proc.newRoll(); grid.repaint(); };
    randomBtn.setTooltip ("New settings for every part that isn't locked, then a new roll.");
    randomBtn.onClick = [this] { proc.randomise(); grid.repaint(); };
    auditionBtn.setTooltip ("Plays the roll into the drop with Ableton stopped.");
    auditionBtn.onClick = [this] { if (proc.isAuditioning()) proc.stopAudition(); else proc.audition(); };
    dropBtn.setTooltip ("The roll ends exactly on this bar, wherever you start playback.");
    dropBtn.onClick = [this] { setChoice ("trigger", 0); };
    noteBtn.setTooltip ("The roll starts wherever you put a MIDI note on PM90's track; LENGTH sets where the drop lands.");
    noteBtn.onClick = [this] { setChoice ("trigger", 1); };
    dropBar.setSliderStyle (juce::Slider::IncDecButtons);
    dropBar.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 50, 30);
    dropAtt = std::make_unique<SA> (proc.apvts, "dropbar", dropBar);
    savePresetBtn.onClick = [this]
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PM90 Presets"); dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Save your preset", dir, "*.pm90");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult() != juce::File()) proc.savePreset (fc.getResult().withFileExtension ("pm90")); });
    };
    loadPresetBtn.onClick = [this]
    {
        auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("PM90 Presets"); dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser> ("Load a preset", dir, "*.pm90");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc) { if (fc.getResult().existsAsFile()) proc.loadPreset (fc.getResult()); grid.repaint(); });
    };
    stepsBtn.onClick = [this] { setChoice ("shape", 0); };
    smoothBtn.onClick = [this] { setChoice ("shape", 1); };
    stepsBtn.setTooltip ("The rate jumps up bar by bar (1/4, 1/8, 1/16...).");
    smoothBtn.setTooltip ("The rate speeds up smoothly all the way.");
    for (auto* b : { &tripBtn, &barFillsBtn, &crashBtn, &clapBtn }) b->setClickingTogglesState (true);
    tripAtt = std::make_unique<BA> (proc.apvts, "triplets", tripBtn);
    barFillsAtt = std::make_unique<BA> (proc.apvts, "barfills", barFillsBtn);
    crashAtt = std::make_unique<BA> (proc.apvts, "crash", crashBtn);
    clapAtt = std::make_unique<BA> (proc.apvts, "clap", clapBtn);
    prevBtn.onClick = [this] { proc.stepSound (-1); };
    nextBtn.onClick = [this] { proc.stepSound (+1); };
    prevBtn.setTooltip ("Previous sound (built-in, then your Drum Finder sounds)."); nextBtn.setTooltip ("Next sound.");
    loadBtn.setTooltip ("Load your own snare / clap (or drag one onto PM90).");
    loadBtn.onClick = [this] { browse ("Load a roll sound", "*.wav;*.aif;*.aiff;*.flac;*.mp3", juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                       [this] (const juce::File& f) { proc.loadSample (f); }); };
    finderBtn.setTooltip ("Pick your sample folder (Splice first). Your snares, claps and percs are added to the < > list.");
    finderBtn.onClick = [this]
    {
        auto start = pm::DrumFinder::spliceFolder();
        if (! start.isDirectory()) start = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
        browse ("Pick your sample folder", "*", juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [this] (const juce::File& f) { if (f.isDirectory()) proc.scanFolder (f); });
        (void) start;
    };
    for (auto* c : std::initializer_list<juce::Component*> { &newBtn, &randomBtn, &auditionBtn, &dropBtn, &noteBtn, &dropBar, &savePresetBtn, &loadPresetBtn,
                                                            &stepsBtn, &smoothBtn, &tripBtn, &barFillsBtn, &crashBtn, &clapBtn, &prevBtn, &nextBtn, &loadBtn, &finderBtn,
                                                            &grid, &dragAudio, &dragMidi })
        addAndMakeVisible (c);
    dragAudio.setTooltip ("Drag onto an audio track: the roll into the drop, plus one bar.");
    dragMidi.setTooltip ("Drag onto a MIDI track (e.g. a Drum Rack): snare D1, clap D#1, kick C1, crash C#2, toms.");

    for (int p2 = 0; p2 < pm::numParts; ++p2)
    {
        auto& u = parts[(size_t) p2];
        u.name.setButtonText (pm::partName (p2));
        u.name.onClick = [this, p2] { selectPart (p2); };
        u.mute.setClickingTogglesState (true); u.solo.setClickingTogglesState (true); u.lock.setClickingTogglesState (true);
        u.m = std::make_unique<BA> (proc.apvts, "p" + juce::String (p2) + "mute", u.mute);
        u.s = std::make_unique<BA> (proc.apvts, "p" + juce::String (p2) + "solo", u.solo);
        u.lock.onClick = [this, p2] { proc.setLocked (p2, parts[(size_t) p2].lock.getToggleState()); };
        u.lock.setTooltip ("Keep this part when you press NEW ROLL, RANDOM or change STYLE.");
        u.dice.onClick = [this, p2] { proc.randomise (p2); grid.repaint(); };
        u.dice.setTooltip ("New settings for this part only.");
        for (auto* c : std::initializer_list<juce::Component*> { &u.name, &u.mute, &u.solo, &u.lock, &u.dice }) addAndMakeVisible (c);
    }

    for (int i = 0; i < numKnobs; ++i)
    {
        auto& k = knobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
        addAndMakeVisible (k);
        knobAtt[(size_t) i] = std::make_unique<SA> (proc.apvts, knobIds[i], k);
        auto& l = label (knobNames[i]); l.setJustificationType (juce::Justification::centred); l.setColour (juce::Label::textColourId, pm::yellow);
        l.getProperties().set ("knob", i);
    }
    for (int i = 0; i < numPartKnobs; ++i)
    {
        auto& k = partKnobs[(size_t) i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 84, 18);
        addAndMakeVisible (k);
        auto& l = label (partKnobNames[i]); l.setJustificationType (juce::Justification::centred); l.setColour (juce::Label::textColourId, pm::yellow);
        l.getProperties().set ("pknob", i);
    }
    partTitle.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    partTitle.setColour (juce::Label::textColourId, pm::yellow);
    addAndMakeVisible (partTitle);
    finderLabel.setFont (juce::FontOptions (12.0f)); finderLabel.setColour (juce::Label::textColourId, pm::grey);
    addAndMakeVisible (finderLabel);
    infoLabel.setFont (juce::FontOptions (12.0f)); infoLabel.setColour (juce::Label::textColourId, pm::grey);
    infoLabel.setJustificationType (juce::Justification::centred);
    infoLabel.setText ("Grid: click to add a hit, drag it to move (hold Shift for off-grid), drag up/down for level, right-click to delete. Changing a setting writes the roll again.",
                       juce::dontSendNotification);
    addAndMakeVisible (infoLabel);

    for (auto t : { "STYLE", "TRIGGER", "LENGTH", "START RATE", "END RATE", "RATE SHAPE", "END FILL", "KICK", "ROLL SOUND" })
        label (t).getProperties().set ("top", t);

    selectPart (0);
    setSize (1280, 900);
    startTimerHz (30);
    timerCallback();
}

PM90AudioProcessorEditor::~PM90AudioProcessorEditor() { setLookAndFeel (nullptr); }

void PM90AudioProcessorEditor::setChoice (const char* id, int index)
{
    if (auto* prm = proc.apvts.getParameter (id)) { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) index)); prm->endChangeGesture(); }
}

void PM90AudioProcessorEditor::browse (const juce::String& title, const juce::String& pat, int flags, std::function<void (const juce::File&)> done)
{
    chooser = std::make_unique<juce::FileChooser> (title, juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), pat);
    chooser->launchAsync (flags, [done] (const juce::FileChooser& fc) { const auto f = fc.getResult(); if (f != juce::File()) done (f); });
}

void PM90AudioProcessorEditor::selectPart (int part)
{
    selected = part;
    for (int i = 0; i < numPartKnobs; ++i)
    {
        partAtt[(size_t) i].reset();
        partAtt[(size_t) i] = std::make_unique<SA> (proc.apvts, "p" + juce::String (part) + partKnobIds[i], partKnobs[(size_t) i]);
    }
    partTitle.setText (juce::String (pm::partName (part)) + " SETTINGS", juce::dontSendNotification);
    for (int i = 0; i < pm::numParts; ++i) parts[(size_t) i].name.setToggleState (i == part, juce::dontSendNotification);
}

bool PM90AudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) for (auto* ext : { ".wav", ".aif", ".aiff", ".flac", ".mp3" }) if (f.endsWithIgnoreCase (ext)) return true;
    return false;
}
void PM90AudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int) { if (! files.isEmpty()) proc.loadSample (juce::File (files[0])); }

void PM90AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (pm::black);
    const float logoH = 32.0f;
    const float logoW = logo.isValid() ? logoH * (float) logo.getWidth() / (float) logo.getHeight() : 0.0f;
    if (logo.isValid()) g.drawImage (logo, juce::Rectangle<float> (22.0f, 18.0f, logoW, logoH), juce::RectanglePlacement::centred);
    const int x = 22 + (int) logoW + 16;
    g.setColour (juce::Colour (0xff3a3a3a)); g.fillRect (x, 15, 2, 38);
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (38.0f, juce::Font::bold));
    g.drawText ("PM90", x + 14, 12, 120, 44, juce::Justification::centredLeft);
    g.setColour (pm::yellow); g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("AUTO ROLL  |  BUILD-UPS THAT LAND ON THE DROP", x + 132, 18, 400, 16, juce::Justification::centredLeft);
    g.setColour (pm::grey); g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Pianoman Productions  |  Est. 1991", x + 132, 36, 300, 14, juce::Justification::centredLeft);

    // status
    const int st = proc.getState();
    const auto r = proc.getRoll();
    juce::String status;
    if (st == 1) status = "ROLLING...  " + juce::String ((int) ((r->lengthBeats - proc.getPositionBeats()) / 4.0 + 0.999)) + " bar(s) to the drop";
    else if (st == 2) status = "DROP!";
    else status = (int) proc.apvts.getRawParameterValue ("trigger")->load() == 0
                      ? "Drop on bar " + juce::String ((int) proc.apvts.getRawParameterValue ("dropbar")->load()) + ". The roll starts on bar "
                        + juce::String ((int) proc.apvts.getRawParameterValue ("dropbar")->load() - (int) proc.apvts.getRawParameterValue ("length")->load())
                      : juce::String ("Waiting for a MIDI note to start the roll");
    g.setColour (st == 2 ? pm::yellow : juce::Colours::white); g.setFont (juce::FontOptions (st == 2 ? 20.0f : 14.0f, juce::Font::bold));
    g.drawText (status, getWidth() - 22 - 520, 20, 520, 28, juce::Justification::right);
    g.setColour (pm::yellow); g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (juce::String (proc.getBpm(), 1) + " BPM", getWidth() - 22 - 200, 46, 200, 16, juce::Justification::right);

    g.setColour (juce::Colour (0xff1e1e1e)); g.drawHorizontalLine (66, 22.0f, (float) getWidth() - 22.0f);
    g.setColour (pm::panel); g.fillRoundedRectangle (22.0f, 506.0f, (float) getWidth() - 44.0f, 344.0f, 8.0f);
    g.setColour (juce::Colour (0xff1e1e1e)); g.drawHorizontalLine (672, 36.0f, (float) getWidth() - 36.0f);
}

void PM90AudioProcessorEditor::resized()
{
    const int w = getWidth();
    auto place = [this] (const char* t, int x, int y, int ww) { for (auto* l : labels) if (l->getProperties()["top"].toString() == t) l->setBounds (x, y, ww, 16); };
    place ("STYLE", 22, 72, 200); styleBox.setBounds (22, 88, 200, 36);
    newBtn.setBounds (232, 86, 130, 40); randomBtn.setBounds (370, 86, 110, 40); auditionBtn.setBounds (488, 86, 120, 40);
    place ("TRIGGER", 622, 72, 200); dropBtn.setBounds (622, 86, 130, 40); dropBar.setBounds (756, 88, 110, 36); noteBtn.setBounds (874, 86, 116, 40);
    savePresetBtn.setBounds (1002, 86, 124, 40); loadPresetBtn.setBounds (1132, 86, w - 22 - 1132, 40);

    const int gy = 136, gx = 262;
    grid.setBounds (gx, gy, w - 22 - gx, pm::RollGrid::headH + pm::numParts * pm::RollGrid::laneH);
    for (int p2 = 0; p2 < pm::numParts; ++p2)
    {
        auto& u = parts[(size_t) p2];
        const int y = gy + pm::RollGrid::headH + p2 * pm::RollGrid::laneH + 6, h = pm::RollGrid::laneH - 12;
        u.name.setBounds (22, y, 72, h); u.mute.setBounds (98, y, 26, h); u.solo.setBounds (128, y, 26, h);
        u.lock.setBounds (158, y, 46, h); u.dice.setBounds (208, y, 46, h);
    }

    const int ry = 386;
    place ("LENGTH", 22, ry, 110); lengthBox.setBounds (22, ry + 16, 110, 32);
    place ("START RATE", 140, ry, 120); startBox.setBounds (140, ry + 16, 120, 32);
    place ("END RATE", 268, ry, 120); endBox.setBounds (268, ry + 16, 120, 32);
    place ("RATE SHAPE", 396, ry, 170); stepsBtn.setBounds (396, ry + 16, 82, 32); smoothBtn.setBounds (482, ry + 16, 82, 32);
    tripBtn.setBounds (572, ry + 16, 104, 32);
    place ("END FILL", 684, ry, 160); fillBox.setBounds (684, ry + 16, 160, 32);
    barFillsBtn.setBounds (852, ry + 16, 112, 32);
    place ("KICK", 972, ry, 150); kickBox.setBounds (972, ry + 16, 150, 32);
    crashBtn.setBounds (1130, ry + 16, w - 22 - 1130, 32);
    const int sy = 448;
    clapBtn.setBounds (22, sy + 8, 130, 32);
    place ("ROLL SOUND", 164, sy - 8, 200); soundBox.setBounds (164, sy + 8, 210, 32);
    prevBtn.setBounds (380, sy + 8, 30, 32); nextBtn.setBounds (414, sy + 8, 30, 32); loadBtn.setBounds (450, sy + 8, 70, 32);
    finderBtn.setBounds (528, sy + 8, 130, 32); finderLabel.setBounds (666, sy + 8, w - 22 - 666, 32);

    const int kw = (w - 44) / numKnobs;
    for (auto* l : labels)
        if (l->getProperties().contains ("knob")) { const int i = (int) l->getProperties()["knob"]; l->setBounds (22 + i * kw, 518, kw, 16); }
    for (int i = 0; i < numKnobs; ++i) knobs[(size_t) i].setBounds (22 + i * kw + kw / 2 - 52, 536, 104, 124);

    partTitle.setBounds (40, 680, 300, 20);
    for (auto* l : labels)
        if (l->getProperties().contains ("pknob")) { const int i = (int) l->getProperties()["pknob"]; l->setBounds (36 + i * 140, 704, 130, 16); }
    for (int i = 0; i < numPartKnobs; ++i) partKnobs[(size_t) i].setBounds (36 + i * 140 + 13, 722, 104, 120);
    dragAudio.setBounds (800, 712, w - 36 - 800, 54);
    dragMidi.setBounds (800, 776, w - 36 - 800, 54);
    infoLabel.setBounds (22, 860, w - 44, 30);
}

void PM90AudioProcessorEditor::timerCallback()
{
    const int shape = (int) proc.apvts.getRawParameterValue ("shape")->load();
    stepsBtn.setToggleState (shape == 0, juce::dontSendNotification);
    smoothBtn.setToggleState (shape == 1, juce::dontSendNotification);
    const int trig = (int) proc.apvts.getRawParameterValue ("trigger")->load();
    dropBtn.setToggleState (trig == 0, juce::dontSendNotification);
    noteBtn.setToggleState (trig == 1, juce::dontSendNotification);
    dropBar.setEnabled (trig == 0);
    const int len = (int) proc.apvts.getRawParameterValue ("length")->load();
    if (lengthBox.getSelectedId() != len) lengthBox.setSelectedId (len, juce::dontSendNotification);
    auditionBtn.setButtonText (proc.isAuditioning() ? "STOP" : "AUDITION");
    auditionBtn.setToggleState (proc.isAuditioning(), juce::dontSendNotification);
    for (int i = 0; i < pm::numParts; ++i) parts[(size_t) i].lock.setToggleState (proc.isLocked (i), juce::dontSendNotification);
    auto& f = proc.getFinder();
    const juce::String snd = "Sound: " + proc.soundName();
    if (f.isScanning()) finderLabel.setText (snd + "   |   Searching... " + juce::String (f.filesChecked()) + " files", juce::dontSendNotification);
    else if (f.total() > 0) finderLabel.setText (snd + "   |   " + juce::String (f.count (pm::snare) + f.count (pm::clap) + f.count (pm::rim) + f.count (pm::perc))
                                                 + " of your snares / claps / percs found", juce::dontSendNotification);
    else finderLabel.setText (snd, juce::dontSendNotification);
    grid.repaint();
    repaint (getWidth() - 560, 16, 540, 48);
}
