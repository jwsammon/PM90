#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

namespace pm
{
const juce::Colour yellow { 0xfff5ff00 };
const juce::Colour black  { 0xff000000 };
const juce::Colour panel  { 0xff121212 };
const juce::Colour grey   { 0xff8a8a8a };

class PMLookAndFeel : public juce::LookAndFeel_V4
{
public:
    PMLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
};

// The roll: snare, clap, kick and crash hits, the riser, and the drop
class RollGrid : public juce::Component
{
public:
    explicit RollGrid (PM90AudioProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static constexpr int laneH = 44, headH = 22;
private:
    float xOf (double beat) const;
    double beatOf (float x) const;
    PM90AudioProcessor& proc;
    pm::Roll edit; bool editing = false; int dragLane = -1; size_t dragIdx = 0; float downY = 0; int downVel = 0;
};

// A button you drag out of the plugin into Ableton (MIDI or audio)
class DragOut : public juce::Component, public juce::SettableTooltipClient
{
public:
    DragOut (juce::String t, std::function<juce::File()> m) : text (std::move (t)), make (std::move (m)) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { busy = false; }
private:
    juce::String text; std::function<juce::File()> make; bool busy = false;
};
} // namespace pm

class PM90AudioProcessorEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit PM90AudioProcessorEditor (PM90AudioProcessor&);
    ~PM90AudioProcessorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;
    void selectPart (int part);
    void setChoice (const char* id, int index);
    void browse (const juce::String& title, const juce::String& pattern, int flags, std::function<void (const juce::File&)> done);
    juce::Label& label (const juce::String& t);

    PM90AudioProcessor& proc;
    pm::PMLookAndFeel lnf;
    juce::Image logo;
    juce::OwnedArray<juce::Label> labels;

    juce::ComboBox styleBox, lengthBox, startBox, endBox, fillBox, kickBox, soundBox;
    juce::TextButton newBtn { "NEW ROLL" }, randomBtn { "RANDOM" }, auditionBtn { "AUDITION" }, dropBtn { "DROP AT BAR" }, noteBtn { "MIDI NOTE" },
                     savePresetBtn { "SAVE PRESET" }, loadPresetBtn { "LOAD PRESET" }, stepsBtn { "STEPS" }, smoothBtn { "SMOOTH" },
                     tripBtn { "TRIPLETS" }, barFillsBtn { "BAR FILLS" }, crashBtn { "CRASH ON DROP" }, clapBtn { "CLAP LAYER" },
                     prevBtn { "<" }, nextBtn { ">" }, loadBtn { "LOAD" }, finderBtn { "DRUM FINDER" };
    juce::Slider dropBar;
    juce::Label finderLabel, partTitle, infoLabel;
    pm::RollGrid grid;
    pm::DragOut dragAudio, dragMidi;

    struct PartUI { juce::TextButton name, mute { "M" }, solo { "S" }, lock { "LOCK" }, dice { "DICE" }; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> m, s; };
    std::array<PartUI, pm::numParts> parts;
    int selected = 0;

    static constexpr int numKnobs = 10, numPartKnobs = 5;
    std::array<juce::Slider, numKnobs> knobs;
    std::array<juce::Slider, numPartKnobs> partKnobs;

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::array<std::unique_ptr<SA>, numKnobs> knobAtt;
    std::array<std::unique_ptr<SA>, numPartKnobs> partAtt;
    std::unique_ptr<SA> dropAtt;
    std::unique_ptr<CA> styleAtt, lengthAtt, startAtt, endAtt, fillAtt, kickAtt, soundAtt;
    std::unique_ptr<BA> tripAtt, barFillsAtt, crashAtt, clapAtt;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PM90AudioProcessorEditor)
};
