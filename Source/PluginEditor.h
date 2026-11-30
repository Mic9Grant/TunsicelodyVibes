// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — editor: the turntable artwork with a live spinning record,
// overlay controls on the painted knobs/faders/buttons, tabbed control pages, pads.
#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

namespace tvui
{
const juce::Colour cyan (0xff1fe6f5), pink (0xffff3d8e), track (0xff16252e), dropBg (0xe0141c22);
inline juce::Font bold (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }

class TvLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TvLookAndFeel();
    juce::Font getLabelFont (juce::Label&) override { return bold (15.0f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return bold (14.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return bold (13.0f); }
    juce::Font getPopupMenuFont() override { return bold (15.0f); }
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minP, float maxP, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
};

// A knob (or combo/toggle) cell for the tab pages
struct Cell : public juce::Component
{
    juce::String label;
    std::unique_ptr<juce::Slider> slider;
    std::unique_ptr<juce::ComboBox> combo;
    std::unique_ptr<juce::TextButton> button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    juce::DropShadowEffect shadow;
    juce::RangedAudioParameter* param = nullptr;
    Cell();
    void paint (juce::Graphics&) override;
    void resized() override;
};

class Page : public juce::Component
{
public:
    struct Item { char kind; int param; const char* label; const char* tip; std::function<void()> action; };
    Page (TunsicelodyProcessor&, std::vector<Item>);
    void resized() override;
    juce::OwnedArray<Cell> combos, toggles, knobs;
};

class PadButton : public juce::Component
{
public:
    PadButton (TunsicelodyProcessor& p, int idx) : proc (p), index (idx) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    float level = 0;
private:
    TunsicelodyProcessor& proc;
    int index;
};

class Waveform : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Waveform (TunsicelodyProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    std::shared_ptr<const tv::AudioData> rec;
private:
    TunsicelodyProcessor& proc;
};

class Content : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit Content (TunsicelodyProcessor&);
    ~Content() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void showTab (int index);
    void chooseFile();
    void chooseLabel();
    void exportChops();
    void tapTempo();
    void refreshNow() { timerCallback(); }

private:
    void timerCallback() override;
    juce::TextButton* makeHotspot (const juce::String& tip, std::function<void()> click);
    juce::Slider* makeOverlay (int param, juce::Slider::SliderStyle style, const juce::String& tip);
    void drawShadowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font, juce::Colour, juce::Justification) const;
    bool inDisc (juce::Point<float> p) const;

    TunsicelodyProcessor& proc;
    TvLookAndFeel lnf;
    juce::Image bg, disc, arm, labelImg;
    juce::String labelImgPath;

    juce::OwnedArray<juce::Slider> overlays;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> overlayAtt;
    juce::OwnedArray<juce::TextButton> hotspots;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
    juce::TextButton *bUpload = nullptr, *bPlay = nullptr, *bPause = nullptr, *bStop = nullptr, *bSpin = nullptr, *bBypass = nullptr, *bQuartz = nullptr;

    juce::OwnedArray<juce::TextButton> tabs;
    juce::OwnedArray<Page> pages;
    int currentTab = 0;

    juce::OwnedArray<juce::TextButton> bottomButtons;
    juce::TextButton *bCue = nullptr, *bHot[4] {}, *bNudgeL = nullptr, *bNudgeR = nullptr, *bTransform = nullptr, *bAuto = nullptr, *bRpm[4] {}, *bReverse = nullptr, *bPower = nullptr, *bRec = nullptr;
    juce::Slider xfader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> xfAtt;
    Waveform waveform;
    juce::OwnedArray<PadButton> pads;

    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<double> taps;

    // scratching
    bool scratching = false; float lastAngle = 0; double handRev = 0;
    int keyFlick = 0, flickFrames = 0;
    double strobeAngle = 0;
    juce::String toast; int toastFrames = 0;
    juce::int64 lastTick = 0;
};
} // namespace tvui

class TunsicelodyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TunsicelodyEditor (TunsicelodyProcessor&);
    ~TunsicelodyEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    tvui::Content& getContent() { return content; }
    static constexpr int baseW = 1280, baseH = 800;

private:
    void timerCallback() override;
    TunsicelodyProcessor& proc;
    tvui::Content content;
    std::unique_ptr<juce::TooltipWindow> tips;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunsicelodyEditor)
};
