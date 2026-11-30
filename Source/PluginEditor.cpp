// © 2026 Danvion Michael Grant — all rights reserved
// Tunsicelody Vibes — editor implementation.
#include "PluginEditor.h"
#include "BinaryData.h"

using namespace tvui;

namespace
{
// Artwork geometry in window coordinates (1280 x 800 logical; artwork is drawn at 2x)
constexpr float kDiscX = 409.0f, kDiscY = 238.0f, kDiscR = 201.9f, kLabelR = 89.0f;
const juce::Rectangle<float> kArm (473.0f, 93.5f, 213.5f, 289.0f);
const juce::Rectangle<float> kDisplay (54.0f, 399.0f, 153.0f, 24.0f);
const juce::Colour hotColours[4] = { juce::Colour (0xffff3d3d), juce::Colour (0xff3dff7a), juce::Colour (0xff3d9bff), juce::Colour (0xffffd23d) };

juce::String fmtTime (double s)
{
    const bool neg = s < 0; s = std::abs (s);
    const int m = (int) (s / 60.0); const double sec = s - m * 60.0;
    return (neg ? "-" : "") + juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (sec, 1).paddedLeft ('0', 4);
}
} // namespace

// ============================================================== TvLookAndFeel
TvLookAndFeel::TvLookAndFeel()
{
    setColour (juce::Label::textColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, dropBg);
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, cyan.withAlpha (0.5f));
    setColour (juce::ComboBox::arrowColourId, cyan);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xf0141c22));
    setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, pink);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xf0141c22));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
    setColour (juce::TooltipWindow::outlineColourId, cyan);
}

void TvLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const float r = std::min (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const bool bip = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bip ? (a0 + a1) * 0.5f : a0;

    if (s.getProperties()["overlay"])
    {
        // live ring around a knob that is painted into the artwork
        juce::Path arc; arc.addCentredArc (c.x, c.y, r - 1.5f, r - 1.5f, 0, std::min (from, ang), std::max (from, ang), true);
        g.setColour (cyan.withAlpha (0.25f)); g.strokePath (arc, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (cyan); g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto p = c.getPointOnCircumference (r * 0.52f, ang);
        g.setColour (cyan.withAlpha (0.35f)); g.fillEllipse (p.x - 5, p.y - 5, 10, 10);
        g.setColour (juce::Colours::white); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5, 5);
        return;
    }
    juce::Path trackArc; trackArc.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (track); g.strokePath (trackArc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, std::min (from, ang), std::max (from, ang), true);
    g.setColour (cyan); g.strokePath (val, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float kr = r - 9.0f;
    juce::ColourGradient grad (juce::Colour (0xff6a6e75), c.x - kr * 0.5f, c.y - kr * 0.6f, juce::Colour (0xff17191c), c.x + kr * 0.6f, c.y + kr * 0.8f, true);
    g.setGradientFill (grad); g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.2f);
    const auto p0 = c.getPointOnCircumference (kr * 0.25f, ang), p1 = c.getPointOnCircumference (kr * 0.85f, ang);
    g.setColour (juce::Colours::white); g.drawLine ({ p0, p1 }, 2.5f);
}

void TvLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    if (style == juce::Slider::LinearVertical)
    {
        const float cw = std::min (b.getWidth(), 30.0f), ch = 15.0f;
        auto cap = juce::Rectangle<float> (cw, ch).withCentre ({ b.getCentreX(), pos });
        g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cap.translated (1.5f, 3.0f), 2.5f);
        juce::ColourGradient grad (juce::Colour (0xffd7dade), cap.getX(), cap.getY(), juce::Colour (0xff53575d), cap.getX(), cap.getBottom(), false);
        g.setGradientFill (grad); g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (cap, 2.5f, 1.0f);
        g.setColour (cyan); g.fillRect (cap.withSizeKeepingCentre (cw - 6, 2.0f));
        (void) s;
        return;
    }
    // horizontal (crossfader)
    auto slot = b.withSizeKeepingCentre (b.getWidth() - 10, 6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.75f)); g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (track.brighter (0.4f)); g.drawRoundedRectangle (slot, 3.0f, 1.0f);
    auto cap = juce::Rectangle<float> (16.0f, std::min (b.getHeight(), 30.0f)).withCentre ({ pos, b.getCentreY() });
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cap.translated (2.0f, 2.0f), 3.0f);
    juce::ColourGradient grad (juce::Colour (0xffd7dade), cap.getX(), cap.getY(), juce::Colour (0xff4a4e54), cap.getRight(), cap.getY(), false);
    g.setGradientFill (grad); g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (pink); g.fillRect (cap.withSizeKeepingCentre (2.0f, cap.getHeight() - 6));
}

void TvLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    const bool on = b.getToggleState();
    if (b.getProperties()["hotspot"])
    {
        if (on)
        {
            for (int k = 3; k >= 1; --k) { g.setColour (cyan.withAlpha (0.10f * (float) k)); g.drawRoundedRectangle (r.expanded ((float) k * 1.6f), 6.0f, 2.5f); }
            g.setColour (cyan); g.drawRoundedRectangle (r, 5.0f, 2.0f);
        }
        if (over || down) { g.setColour (juce::Colours::white.withAlpha (down ? 0.18f : 0.08f)); g.fillRoundedRectangle (r, 5.0f); }
        return;
    }
    const juce::Colour base = b.getProperties()["accent"].toString() == "cyan" ? cyan : pink;
    if (on) { g.setColour (base.withAlpha (down ? 1.0f : 0.85f)); g.fillRoundedRectangle (r, 5.0f); }
    else { g.setColour (juce::Colours::black.withAlpha (over ? 0.45f : 0.32f)); g.fillRoundedRectangle (r, 5.0f); }
    g.setColour (base.withAlpha (over ? 1.0f : 0.8f)); g.drawRoundedRectangle (r, 5.0f, 1.5f);
}

void TvLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    if (b.getButtonText().isEmpty()) return;
    g.setFont (getTextButtonFont (b, b.getHeight()));
    auto r = b.getLocalBounds().reduced (3, 0);
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawFittedText (b.getButtonText(), r.translated (1, 1), juce::Justification::centred, 1, 0.8f);
    g.setColour (juce::Colours::white); g.drawFittedText (b.getButtonText(), r, juce::Justification::centred, 1, 0.8f);
}

void TvLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (dropBg); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (cyan.withAlpha (0.5f)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    juce::Path p; const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    p.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (cyan); g.fillPath (p);
}

void TvLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 26, box.getHeight() - 2);
    label.setFont (bold (14.0f));
}

// ============================================================== Cell / Page
Cell::Cell()
{
    shadow.setShadowProperties (juce::DropShadow (juce::Colours::black, 6, { 1, 2 }));
    setComponentEffect (&shadow);
}

void Cell::paint (juce::Graphics& g)
{
    if (slider == nullptr && combo == nullptr) return;
    g.setColour (juce::Colours::white);
    g.setFont (bold (13.0f));
    g.drawFittedText (label, getLocalBounds().removeFromTop (15), juce::Justification::centred, 1, 0.75f);
}

void Cell::resized()
{
    auto r = getLocalBounds();
    if (slider) { r.removeFromTop (15); slider->setBounds (r); }
    else if (combo) { r.removeFromTop (15); combo->setBounds (r.removeFromTop (27)); }
    else if (button) button->setBounds (r);
}

Page::Page (TunsicelodyProcessor& p, std::vector<Item> items)
{
    const ParamDef* defs = paramDefs();
    for (auto& it : items)
    {
        auto* c = new Cell();
        c->label = it.label;
        if (it.kind == 'k')
        {
            c->slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            c->slider->setTextBoxStyle (juce::Slider::TextBoxBelow, true, 110, 16);
            c->slider->setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
            c->sa = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (p.apvts, defs[it.param].id, *c->slider);
            c->slider->setTooltip (juce::String (defs[it.param].name) + ": " + it.tip);
            c->addAndMakeVisible (*c->slider);
            knobs.add (c);
        }
        else if (it.kind == 'c')
        {
            c->combo = std::make_unique<juce::ComboBox>();
            c->combo->addItemList (juce::StringArray::fromTokens (defs[it.param].choices, "|", ""), 1);
            c->ca = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, defs[it.param].id, *c->combo);
            c->combo->setTooltip (juce::String (defs[it.param].name) + ": " + it.tip);
            c->addAndMakeVisible (*c->combo);
            combos.add (c);
        }
        else
        {
            c->button = std::make_unique<juce::TextButton> (it.label);
            if (it.kind == 't')
            {
                c->button->setClickingTogglesState (true);
                c->ba = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, defs[it.param].id, *c->button);
                c->button->setTooltip (juce::String (defs[it.param].name) + ": " + it.tip);
            }
            else
            {
                c->button->getProperties().set ("accent", "cyan");
                c->button->onClick = it.action;
                c->button->setTooltip (it.tip);
            }
            c->addAndMakeVisible (*c->button);
            toggles.add (c);
        }
        addAndMakeVisible (c);
    }
}

void Page::resized()
{
    auto r = getLocalBounds().reduced (4, 0);
    const int gap = 6;
    auto layoutRow = [&] (juce::OwnedArray<Cell>& arr, int perRow, int h)
    {
        for (int i = 0; i < arr.size(); i += perRow)
        {
            auto row = r.removeFromTop (h);
            const int cnt = std::min (perRow, arr.size() - i);
            const int cw = (row.getWidth() - gap * (perRow - 1)) / perRow;
            const int used = cnt * cw + (cnt - 1) * gap;
            row = row.withSizeKeepingCentre (used, h);
            for (int k = 0; k < cnt; ++k) arr[i + k]->setBounds (row.removeFromLeft (cw)), row.removeFromLeft (gap);
            r.removeFromTop (gap);
        }
    };
    layoutRow (combos, 4, 44);
    layoutRow (toggles, toggles.size() > 6 ? 4 : std::max (1, toggles.size()), 28);
    r.removeFromTop (4);
    const int rows = (knobs.size() + 3) / 4;
    layoutRow (knobs, 4, rows > 0 ? std::min (98, (r.getHeight() - gap * rows) / rows) : 98);
}

// ============================================================== pads & waveform
void PadButton::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.5f);
    const juce::Colour rowCol[4] = { juce::Colour (0xffff3d5a), juce::Colour (0xffffa53d), juce::Colour (0xff3dd2ff), juce::Colour (0xffc63dff) };
    const juce::Colour col = rowCol[index / 4];
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.translated (1.5f, 2.5f), 6.0f);
    juce::ColourGradient grad (juce::Colour (0xff2a2d31), r.getX(), r.getY(), juce::Colour (0xff121315), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad); g.fillRoundedRectangle (r, 6.0f);
    if (level > 0.01f)
    {
        g.setColour (col.withAlpha (std::min (1.0f, 0.25f + level * 0.75f))); g.fillRoundedRectangle (r.reduced (2.0f), 5.0f);
    }
    g.setColour (col.withAlpha (0.9f)); g.drawRoundedRectangle (r, 6.0f, 1.6f);
    const char* banks = "ABCD";
    const int bank = juce::jlimit (0, 3, (int) proc.pv (pid::padBank));
    g.setFont (bold (14.0f));
    g.setColour (juce::Colours::black.withAlpha (0.8f)); g.drawText (juce::String::charToString (banks[bank]) + juce::String (index + 1), r.translated (1, 1), juce::Justification::centred);
    g.setColour (juce::Colours::white); g.drawText (juce::String::charToString (banks[bank]) + juce::String (index + 1), r, juce::Justification::centred);
}
void PadButton::mouseDown (const juce::MouseEvent& e) { proc.padFromUI (index, true, juce::jlimit (0.3f, 1.0f, 1.0f - (float) e.y / (float) getHeight() * 0.6f)); }
void PadButton::mouseUp (const juce::MouseEvent&) { proc.padFromUI (index, false); }

void Waveform::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (cyan.withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    if (! rec || rec->overview.empty()) return;
    const int w = getWidth(); const float mid = r.getCentreY(), hh = r.getHeight() * 0.46f;
    const int cols = (int) rec->overview.size();
    for (int x = 2; x < w - 2; ++x)
    {
        const auto& c = rec->overview[(size_t) juce::jlimit (0, cols - 1, x * cols / w)];
        const float lo = std::min (1.0f, c.lo * 2.2f) * hh, mi = std::min (1.0f, c.mid * 2.4f) * hh, hi = std::min (1.0f, c.hi * 3.0f) * hh;
        g.setColour (juce::Colour (0xffff3b47).withAlpha (0.85f)); g.drawVerticalLine (x, mid - lo, mid + lo);
        g.setColour (juce::Colour (0xff3dff8a).withAlpha (0.75f)); g.drawVerticalLine (x, mid - mi, mid + mi);
        g.setColour (juce::Colour (0xff4aa8ff).withAlpha (0.8f)); g.drawVerticalLine (x, mid - hi, mid + hi);
    }
    const double len = std::max (1e-6, rec->seconds());
    // chop markers (pads source = the record)
    if ((int) proc.pv (pid::padSource) == 0)
    {
        int64_t taps[64]; for (int i = 0; i < 64; ++i) taps[i] = proc.tapPoints[(size_t) i].load();
        const int divs[] = { 4, 8, 16, 32, 64 };
        tv::SliceMap m; tv::computeSlices (*rec, (tv::ChopMode) juce::jlimit (0, 2, (int) proc.pv (pid::chopMode)), divs[juce::jlimit (0, 4, (int) proc.pv (pid::gridDiv))], taps, m);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        for (int i = 0; i < m.count; ++i) if (m.end[i] > m.start[i]) g.drawVerticalLine ((int) (m.start[i] / (double) rec->length() * w), r.getY() + 2, r.getBottom() - 2);
    }
    for (int i = 0; i < 5; ++i)
    {
        const double c = proc.cues[(size_t) i].load();
        if (c < 0) continue;
        const float x = (float) (c / len) * (float) w;
        g.setColour (i == 0 ? juce::Colour (0xffff9d2e) : hotColours[i - 1]);
        juce::Path tri; tri.addTriangle (x - 5, r.getY(), x + 5, r.getY(), x, r.getY() + 8); g.fillPath (tri);
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    }
    const float px = (float) (juce::jlimit (0.0, 1.0, proc.uiPosSec.load() / len)) * (float) w;
    g.setColour (juce::Colours::white); g.fillRect (px - 1.0f, r.getY(), 2.0f, r.getHeight());
}
void Waveform::mouseDown (const juce::MouseEvent& e) { proc.pushCommand (TunsicelodyProcessor::cNeedleDrop, juce::jlimit (0.0, 1.0, (double) e.x / getWidth())); }

// ============================================================== Content
juce::TextButton* Content::makeHotspot (const juce::String& tip, std::function<void()> click)
{
    auto* b = hotspots.add (new juce::TextButton());
    b->getProperties().set ("hotspot", true);
    b->setTooltip (tip);
    if (click) b->onClick = std::move (click);
    addAndMakeVisible (b);
    return b;
}

juce::Slider* Content::makeOverlay (int param, juce::Slider::SliderStyle style, const juce::String& tip)
{
    auto* s = overlays.add (new juce::Slider (style, juce::Slider::NoTextBox));
    s->getProperties().set ("overlay", true);
    s->setPopupDisplayEnabled (true, true, this);
    s->setTooltip (juce::String (paramDefs()[param].name) + ": " + tip);
    overlayAtt.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, paramDefs()[param].id, *s));
    if (auto* prm = proc.apvts.getParameter (paramDefs()[param].id))
        s->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    addAndMakeVisible (s);
    return s;
}

Content::Content (TunsicelodyProcessor& p) : proc (p), waveform (p)
{
    setOpaque (true);
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);
    bg = juce::ImageCache::getFromMemory (BinaryData::background_jpg, BinaryData::background_jpgSize);
    disc = juce::ImageCache::getFromMemory (BinaryData::disc_png, BinaryData::disc_pngSize);
    arm = juce::ImageCache::getFromMemory (BinaryData::arm_png, BinaryData::arm_pngSize);

    using SS = juce::Slider;
    // painted knobs
    makeOverlay (pid::gain, SS::RotaryHorizontalVerticalDrag, "trim before the mixer and saturation")->setBounds (59, 37, 47, 47);
    makeOverlay (pid::pitchRange, SS::RotaryHorizontalVerticalDrag, "how far the pitch fader reaches (8% to 100%)")->setBounds (158, 37, 47, 47);
    makeOverlay (pid::drive, SS::RotaryHorizontalVerticalDrag, "pushes the phono preamp into warm clipping")->setBounds (46, 240, 36, 36);
    makeOverlay (pid::bassDrive, SS::RotaryHorizontalVerticalDrag, "input-transformer weight and low-end drive")->setBounds (46, 293, 36, 36);
    makeOverlay (pid::tone, SS::RotaryHorizontalVerticalDrag, "smooth analog high roll-off (fully right = open)")->setBounds (568, 421, 46, 46);
    makeOverlay (pid::reverb, SS::RotaryHorizontalVerticalDrag, "send to the built-in reverb")->setBounds (633, 421, 46, 46);
    makeOverlay (pid::master, SS::RotaryHorizontalVerticalDrag, "final plugin output level")->setBounds (691, 421, 46, 46);
    // painted faders
    makeOverlay (pid::pitch, SS::LinearVertical, "the classic tempo slider (up = faster). Double-click to centre.")->setBounds (106, 174, 30, 156);
    makeOverlay (pid::wowFlutter, SS::LinearVertical, "scales wow and flutter together (middle = as set on the MOTOR page)")->setBounds (636, 222, 27, 98);
    makeOverlay (pid::wear, SS::LinearVertical, "Mint to dollar bin: hiss, crackle, wear and dulling in one move")->setBounds (673, 222, 27, 98);
    makeOverlay (pid::lineFader, SS::LinearVertical, "channel line fader")->setBounds (711, 222, 27, 98);
    // painted buttons
    bUpload = makeHotspot ("Load a record: WAV, MP3, FLAC, AIFF or OGG (or drag a file onto the turntable)", [this] { chooseFile(); });
    bUpload->setBounds (52, 363, 157, 29);
    bPlay = makeHotspot ("PLAY: drop the needle and start the motor (Space)", [this] { proc.pushCommand (TunsicelodyProcessor::cPlay); });
    bPlay->setBounds (52, 433, 36, 30);
    bPause = makeHotspot ("PAUSE: motor off, the platter spins down over the Brake Time", [this] { proc.pushCommand (TunsicelodyProcessor::cPause); });
    bPause->setBounds (92, 433, 36, 30);
    bStop = makeHotspot ("STOP: spin down, lift the arm and go back to the cue point", [this] { proc.pushCommand (TunsicelodyProcessor::cStop); });
    bStop->setBounds (130, 433, 37, 30);
    bSpin = makeHotspot ("SPIN: classic spinback flick (key S)", [this] { proc.pushCommand (TunsicelodyProcessor::cSpinback); });
    bSpin->setBounds (170, 433, 37, 30);
    bBypass = makeHotspot ("BYPASS: hear the raw file with no vinyl, mixer or lo-fi colour", {});
    bBypass->setClickingTogglesState (true);
    bBypass->setBounds (231, 433, 30, 30);
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, paramDefs()[pid::bypass].id, *bBypass));
    bQuartz = makeHotspot ("QUARTZ LOCK: snaps pitch to exactly 0.0% whatever the fader says", {});
    bQuartz->setClickingTogglesState (true);
    bQuartz->setBounds (639, 380, 31, 21);
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, paramDefs()[pid::quartz].id, *bQuartz));

    // tab pages
    const char* tabNames[] = { "MOTOR", "ARM", "VINYL", "MIXER", "LO-FI", "PADS", "SCRATCH", "DECK" };
    for (int i = 0; i < 8; ++i)
    {
        auto* t = tabs.add (new juce::TextButton (tabNames[i]));
        t->getProperties().set ("accent", "cyan");
        t->setRadioGroupId (77);
        t->setClickingTogglesState (true);
        t->onClick = [this, i] { showTab (i); };
        addAndMakeVisible (t);
    }
    using I = Page::Item;
    pages.add (new Page (proc, {
        I { 'c', pid::driveType, "DRIVE", "direct drive is tight, belt is slow and wobbly, idler rumbles", {} },
        I { 'c', pid::slipmat, "SLIPMAT", "how freely the record slips: butter rug recovers fastest after a scratch", {} },
        I { 't', pid::wowSync, "WOW SYNC", "lock the wow cycle to one platter revolution", {} },
        I { 't', pid::power, "POWER", "turn off while spinning for a natural coast-down", {} },
        I { 'k', pid::torque, "TORQUE", "how fast the platter gets back to speed after you hold or spin it", {} },
        I { 'k', pid::startTime, "START-UP", "time to reach full speed after PLAY", {} },
        I { 'k', pid::brakeTime, "BRAKE", "time to stop after PAUSE/STOP (0 = instant)", {} },
        I { 'k', pid::inertia, "PLATTER WT", "heavy aluminium platter vs light portable", {} },
        I { 'k', pid::wowDepth, "WOW", "slow pitch drift (off-centre hole, belt stretch)", {} },
        I { 'k', pid::wowRate, "WOW RATE", "speed of the drift when WOW SYNC is off", {} },
        I { 'k', pid::flutterDepth, "FLUTTER", "fast subtle warble from motor cogging", {} },
        I { 'k', pid::flutterRate, "FLUT RATE", "frequency of the flutter", {} },
        I { 'k', pid::rumble, "RUMBLE", "low mechanical motor rumble", {} },
        I { 'k', pid::bearing, "BEARING", "worn spindle-bearing grind", {} },
        I { 'k', pid::offCenter, "OFF-CENTER", "badly punched hole: pitch sways once per revolution", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::cartridge, "CARTRIDGE", "M44-7 punchy bass, Concorde crisp highs, ceramic lo-fi, elliptical hi-fi", {} },
        I { 'c', pid::stylus, "STYLUS TIP", "spherical is warm, elliptical bright, MicroLine detailed with less IGD", {} },
        I { 't', pid::grooveLock, "SKIP-PROOF", "the needle never jumps, however hard you scratch", {} },
        I { 't', pid::autoReturn, "AUTO-RETURN", "lift the arm at the run-out groove", {} },
        I { 'a', -1, "CLEAN STYLUS", "blow the dust bunny off the needle", [this] { proc.pushCommand (TunsicelodyProcessor::cCleanStylus); toast = "Stylus cleaned"; toastFrames = 60; } },
        I { 'k', pid::stylusWear, "STYLUS WEAR", "worn diamond: fizzy highs and sibilance", {} },
        I { 'k', pid::dustBuild, "DUST BUILD", "how fast fluff collects on the needle (muffles the sound)", {} },
        I { 'k', pid::igd, "IGD", "inner-groove distortion: grows as the needle nears the label", {} },
        I { 'k', pid::trackForce, "TRACK FORCE", "too light mistracks and skips; too heavy dulls the highs", {} },
        I { 'k', pid::antiSkate, "ANTI-SKATE", "match the tracking force; a mismatch tilts the stereo and causes skips", {} },
        I { 'k', pid::separation, "SEPARATION", "cartridge crosstalk between left and right", {} },
        I { 'k', pid::azimuth, "AZIMUTH", "tilted headshell: left/right level shift", {} },
        I { 'k', pid::vta, "VTA", "tonearm height: tilts the tone darker or brighter", {} },
        I { 'k', pid::armRes, "ARM RES", "sub-bass tonearm resonance around 10 Hz", {} },
        I { 'k', pid::thump, "DROP THUMP", "the thud when the needle lands", {} },
        I { 'k', pid::skipSens, "SKIP", "how easily hard scratching or heavy bass makes the needle jump", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::recordSize, "SIZE", "7-inch records are cut at 45 and suffer more inner-groove distortion", {} },
        I { 'c', pid::pressing, "PRESSING", "180g is quiet and flat; flexi and acetate are noisy and warp", {} },
        I { 'c', pid::warpProfile, "WARP", "dish = slow wave, edge = a thump each revolution", {} },
        I { 'c', pid::hum, "HUM", "ungrounded-turntable buzz", {} },
        I { 't', pid::pitchFollow, "PITCH FOLLOW", "crackle speeds up, slows and reverses with the platter", {} },
        I { 't', pid::wetPlay, "WET PLAY", "play the record wet: less crackle, softer transients", {} },
        I { 't', pid::runOut, "RUN-OUT", "rhythmic run-out groove crackle after the track", {} },
        I { 't', pid::lockedGroove, "LOCKED", "the needle loops one revolution like a scratched record", {} },
        I { 'a', -1, "BRUSH", "record cleaning brush: removes the dirt that builds up while you play", [this] { proc.pushCommand (TunsicelodyProcessor::cBrush); toast = "Record brushed"; toastFrames = 60; } },
        I { 'k', pid::dust, "DUST", "light high crackle density", {} },
        I { 'k', pid::dustTone, "DUST TONE", "fine sand to sharp ticks", {} },
        I { 'k', pid::pops, "POPS", "heavier random pops and clicks", {} },
        I { 'k', pid::staticPops, "STATIC", "sharp electrostatic discharges", {} },
        I { 'k', pid::hiss, "HISS", "the vinyl noise floor", {} },
        I { 'k', pid::deepScratch, "DEEP SCRATCH", "a tick once per revolution at the same spot", {} },
        I { 'k', pid::warp, "WARP", "heat-warped record: pitch bends and low thumps", {} },
        I { 'k', pid::cueBurn, "CUE BURN", "extra hiss where you scratch the same spot a lot", {} },
        I { 'k', pid::crackleWidth, "WIDTH", "mono to wide stereo crackle", {} },
        I { 'k', pid::leadIn, "LEAD-IN", "silent crackly groove before the music starts", {} },
        I { 'k', pid::humLevel, "HUM LEVEL", "ground-loop hum volume", {} },
        I { 'k', pid::noiseDuck, "DUCKING", "noise dips under loud music and rises in quiet parts", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::monoMode, "MONO", "sum to mono (boom-bap trick) or take only one side", {} },
        I { 'c', pid::msMode, "MID/SIDE", "keep only the centre or only the sides", {} },
        I { 't', pid::killLow, "KILL LO", "bass kill", {} },
        I { 't', pid::killMid, "KILL MID", "mid kill", {} },
        I { 't', pid::killHigh, "KILL HI", "treble kill", {} },
        I { 't', pid::phono, "PHONO", "off = LINE: the thin un-EQ'd phono sound", {} },
        I { 't', pid::phaseInv, "PHASE", "flip polarity", {} },
        I { 't', pid::limiter, "CLIPPER", "soft clipper on the output", {} },
        I { 't', pid::fxPost, "FX POST", "on: reverb tails ring out after you cut the fader", {} },
        I { 'k', pid::eqLow, "LOW", "isolator low band (all the way down = kill)", {} },
        I { 'k', pid::eqMid, "MID", "isolator mid band", {} },
        I { 'k', pid::eqHigh, "HIGH", "isolator high band", {} },
        I { 'k', pid::filter, "FILTER", "left = low-pass, right = high-pass", {} },
        I { 'k', pid::filterRes, "RESO", "filter squelch", {} },
        I { 'k', pid::xLow, "LO X-OVER", "low/mid split point", {} },
        I { 'k', pid::xHigh, "HI X-OVER", "mid/high split point", {} },
        I { 'k', pid::dryWet, "DRY/WET", "blend the raw file with the full turntable sound", {} },
        I { 'k', pid::lineCurve, "LINE CURVE", "channel fader curve", {} },
        I { 'k', pid::xCurve, "XF CURVE", "smooth fade to razor cut", {} },
        I { 'k', pid::cutLag, "CUT-IN", "crossfader dead zone before sound opens", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::preamp, "PREAMP", "solid-state DJ mixer, warm tube, or gritty 70s home stereo", {} },
        I { 'c', pid::dac, "SAMPLER DAC", "SP-1200, MPC60, MPC3000, S950 or SP-404 converters", {} },
        I { 'c', pid::room, "SPEAKER", "listen through a boombox, crate-shop portable or monitors", {} },
        I { 't', pid::antiAlias, "ANTI-ALIAS", "off = the raw aliasing ring of old samplers", {} },
        I { 'k', pid::bits, "BITS", "bit depth (when the DAC is Off)", {} },
        I { 'k', pid::srate, "RATE", "sample rate (when the DAC is Off)", {} },
        I { 'k', pid::cassette, "CASSETTE", "bounce through a tape deck: wobble, hiss, dropouts", {} },
        I { 'k', pid::sp404, "SP-404 COMP", "pumping lo-fi compression", {} },
        I { 'k', pid::riaaCal, "RIAA CAL", "detune the RIAA curve for vintage colour", {} },
        I { 'k', pid::monoBass, "MONO BASS", "keep the sub bass mono below this frequency", {} },
        I { 'k', pid::drive, "SATURATION", "phono preamp drive", {} },
        I { 'k', pid::bassDrive, "BASS DRIVE", "transformer weight", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::chopMode, "CHOP", "grid slices, detected transients, or your own taps", {} },
        I { 'c', pid::gridDiv, "SLICES", "how many equal grid slices", {} },
        I { 'c', pid::padSource, "SOURCE", "chop the record, or what you recorded with REC", {} },
        I { 'c', pid::padMode, "PAD MODE", "one-shot plays to the end, gate stops on release, loop repeats", {} },
        I { 'c', pid::levels, "16 LEVELS", "spread the last pad across all 16 by pitch, velocity or filter", {} },
        I { 'c', pid::noteRepeat, "REPEAT", "hold a pad to stutter in time with FL", {} },
        I { 'c', pid::padBank, "BANK", "banks A-D give 64 chops", {} },
        I { 't', pid::choke, "CHOKE", "pads cut each other off", {} },
        I { 't', pid::padReverse, "REVERSE", "play chops backwards", {} },
        I { 't', pid::zeroSnap, "ZERO SNAP", "start chops on a zero crossing (no clicks)", {} },
        I { 't', pid::microFade, "FADES", "tiny de-click fades at chop edges", {} },
        I { 't', pid::normalize, "NORMALIZE", "boost quiet records to a healthy level", {} },
        I { 't', pid::tapArm, "TAP ARM", "in Tap-Chop mode, hitting a pad marks a slice at the needle", {} },
        I { 'a', -1, "REC", "record the turntable output (scratches and all) into the sampler; click again to stop", [this] { proc.pushCommand (TunsicelodyProcessor::cRecordToggle); } },
        I { 'a', -1, "EXPORT CHOPS", "save every slice as a WAV you can drag into FL", [this] { exportChops(); } },
        I { 'k', pid::padPitch, "PITCH", "transpose all pads", {} },
        I { 'k', pid::padAttack, "ATTACK", "fade-in of each hit", {} },
        I { 'k', pid::padRelease, "RELEASE", "fade-out after release (gate/loop)", {} },
        I { 'k', pid::padFilter, "FILTER", "low-pass on the pads", {} },
        I { 'k', pid::swing, "SWING", "MPC swing for note repeat", {} },
        I { 'k', pid::padLevel, "LEVEL", "pad volume", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::pattern, "PATTERN", "baby, chirp, transformer, flare, tear, orbit, crab", {} },
        I { 'c', pid::patternLen, "LENGTH", "one pattern cycle, synced to FL's tempo", {} },
        I { 't', pid::autoScratch, "AUTO", "run the scratch pattern in time with FL (or hold MIDI notes C5-F#5)", {} },
        I { 't', pid::hamster, "HAMSTER", "reverse the crossfader direction", {} },
        I { 't', pid::slip, "SLIP", "the track keeps running underneath while you scratch", {} },
        I { 't', pid::reverse, "REVERSE", "spin the platter backwards", {} },
        I { 'k', pid::throwRev, "THROW", "how far each pattern stroke moves the record", {} },
        I { 'k', pid::humanize, "HUMANIZE", "timing and length variations so it sounds hand-played", {} },
        I { 'k', pid::dragSens, "DRAG SENS", "how much mouse movement turns the record", {} },
        I { 'k', pid::spinback, "SPINBACK", "how hard the SPIN flick throws the record backwards", {} },
        I { 'k', pid::releaseTime, "RELEASE", "how smoothly the record picks up after you let go", {} } }));
    pages.add (new Page (proc, {
        I { 'c', pid::syncMode, "TEMPO SYNC", "move the pitch to match FL's tempo (needs the record BPM)", {} },
        I { 'c', pid::rpm, "RPM", "33, 45, 78 or the 33+45 combo trick", {} },
        I { 'c', pid::vinylColor, "VINYL", "colour of the spinning record", {} },
        I { 't', pid::transportLock, "DAW LOCK", "start/stop with FL's play button", {} },
        I { 't', pid::trimSilence, "TRIM", "strip silence from files when loading", {} },
        I { 't', pid::eco, "ECO", "slower animation to save CPU (audio unchanged)", {} },
        I { 't', pid::tooltips, "TIPS", "show these explanations", {} },
        I { 'a', -1, "TAP TEMPO", "tap 4+ times to set the record BPM", [this] { tapTempo(); } },
        I { 'a', -1, "LABEL ART", "put your own picture on the centre label", [this] { chooseLabel(); } },
        I { 'a', -1, "FACTORY", "load the built-in 90 BPM break", [this] { proc.loadFactoryRecord(); toast = "Factory break loaded"; toastFrames = 60; } },
        I { 'k', pid::sourceBpm, "RECORD BPM", "tempo of the record at 0% (detected on load)", {} },
        I { 'k', pid::seed, "SEED", "same seed = same crackle every time", {} },
        I { 'k', pid::leadIn, "LEAD-IN", "silent groove before the music", {} } }));
    for (auto* pg : pages) addChildComponent (pg);

    // bottom strip
    auto mk = [this] (const juce::String& t, const juce::String& tip, const char* accent = "pink") {
        auto* b = bottomButtons.add (new juce::TextButton (t));
        b->getProperties().set ("accent", accent);
        b->setTooltip (tip);
        addAndMakeVisible (b);
        return b;
    };
    bCue = mk ("CUE", "Playing: jump back to the cue and stop. Stopped: set the cue here (MIDI G#4 / note 57)");
    bCue->onClick = [this] { proc.pushCommand (TunsicelodyProcessor::cCue); };
    for (int i = 0; i < 4; ++i)
    {
        bHot[i] = mk (juce::String (i + 1), "Hot cue " + juce::String (i + 1) + ": click to set, click again to jump, shift-click to clear (keys 1-4)");
        bHot[i]->onClick = [this, i] {
            if (juce::ModifierKeys::currentModifiers.isShiftDown()) proc.pushCommand (TunsicelodyProcessor::cHotCueClear, i + 1);
            else proc.pushCommand (TunsicelodyProcessor::cHotCue, i + 1);
        };
    }
    bNudgeL = mk ("<<", "Nudge back: drag the platter rim (hold; or hold the Left arrow key)", "cyan");
    bNudgeR = mk (">>", "Nudge forward: push the spindle (hold; or hold the Right arrow key)", "cyan");
    bNudgeL->onStateChange = [this] { proc.nudge = bNudgeL->isDown() ? -1 : (bNudgeR->isDown() ? 1 : 0); };
    bNudgeR->onStateChange = [this] { proc.nudge = bNudgeR->isDown() ? 1 : (bNudgeL->isDown() ? -1 : 0); };
    bTransform = mk ("TRANSFORM", "Hold to cut the sound (key C, or MIDI B4 / note 59)");
    bTransform->onStateChange = [this] { const bool d = bTransform->isDown(); if ((proc.pv (pid::transform) > 0.5f) != d) proc.setParam (pid::transform, d ? 1.0f : 0.0f); };
    bAuto = mk ("AUTO SCRATCH", "Run the selected scratch pattern in time with FL", "cyan");
    bAuto->setClickingTogglesState (true);
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, paramDefs()[pid::autoScratch].id, *bAuto));
    const char* rpmNames[] = { "33", "45", "78", "33+45" };
    for (int i = 0; i < 4; ++i)
    {
        bRpm[i] = mk (rpmNames[i], i == 3 ? "Press 33 and 45 together: the classic ~39 RPM trick" : juce::String ("Play at ") + rpmNames[i] + " RPM", "cyan");
        bRpm[i]->onClick = [this, i] { proc.setParam (pid::rpm, (float) i); };
    }
    bReverse = mk ("REVERSE", "Spin the platter backwards", "cyan");
    bReverse->setClickingTogglesState (true);
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, paramDefs()[pid::reverse].id, *bReverse));
    bPower = mk ("POWER", "Turntable power: switch off while spinning for a natural coast-down", "cyan");
    bPower->setClickingTogglesState (true);
    buttonAtt.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, paramDefs()[pid::power].id, *bPower));
    bRec = mk ("REC", "Record-to-sampler: capture the turntable output (pitch, scratches, crackle) for the pads");
    bRec->onClick = [this] { proc.pushCommand (TunsicelodyProcessor::cRecordToggle); };

    xfader.setSliderStyle (juce::Slider::LinearHorizontal);
    xfader.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    xfader.setTooltip ("Crossfader: the deck is on the left. Also follows the MIDI mod wheel.");
    xfAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramDefs()[pid::xfader].id, xfader);
    addAndMakeVisible (xfader);
    addAndMakeVisible (waveform);
    waveform.setTooltip ("Colour waveform (red bass, green mids, blue highs). Click to drop the needle there.");
    for (int i = 0; i < 16; ++i) addAndMakeVisible (pads.add (new PadButton (proc, i)));

    showTab (0);
    startTimerHz (30);
}

Content::~Content()
{
    stopTimer();
    proc.handActive = false;
    proc.nudge = 0;
    setLookAndFeel (nullptr);
}

void Content::showTab (int index)
{
    currentTab = juce::jlimit (0, pages.size() - 1, index);
    for (int i = 0; i < pages.size(); ++i) pages[i]->setVisible (i == currentTab);
    for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == currentTab, juce::dontSendNotification);
}

void Content::resized()
{
    // tabs + pages (right panel)
    auto tabRow = juce::Rectangle<int> (780, 46, 470, 28);
    const int tw = tabRow.getWidth() / tabs.size();
    for (auto* t : tabs) t->setBounds (tabRow.removeFromLeft (tw).reduced (1, 0));
    for (auto* pg : pages) pg->setBounds (778, 82, 474, 418);

    // bottom strip
    waveform.setBounds (44, 528, 942, 62);
    int x = 572;
    bCue->setBounds (x, 602, 58, 34); x += 62;
    for (auto* b : bHot) { b->setBounds (x, 602, 44, 34); x += 48; }
    bNudgeL->setBounds (x, 602, 50, 34); x += 54;
    bNudgeR->setBounds (x, 602, 50, 34);
    xfader.setBounds (150, 662, 210, 34);
    bTransform->setBounds (372, 662, 104, 34);
    bAuto->setBounds (482, 662, 118, 34);
    x = 612;
    for (auto* b : bRpm) { b->setBounds (x, 662, b == bRpm[3] ? 62 : 46, 34); x += (b == bRpm[3] ? 66 : 50); }
    bReverse->setBounds (840, 662, 76, 34);
    bPower->setBounds (920, 662, 66, 34);
    bRec->setBounds (920, 708, 66, 30);
    for (int i = 0; i < 16; ++i)
    {
        const int col = i % 4, row = 3 - i / 4;      // pad 1 bottom-left, MPC style
        pads[i]->setBounds (1004 + col * 60, 540 + row * 60, 56, 56);
    }
}

bool Content::inDisc (juce::Point<float> p) const { return p.getDistanceFrom ({ kDiscX, kDiscY }) <= kDiscR; }

void Content::drawShadowText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Font f, juce::Colour c, juce::Justification j) const
{
    g.setFont (f);
    g.setColour (juce::Colours::black.withAlpha (0.85f)); g.drawText (t, r.translated (1.0f, 2.0f), j, false);
    g.setColour (c); g.drawText (t, r, j, false);
}

void Content::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (bg, getLocalBounds().toFloat(), juce::RectanglePlacement::fillDestination);

    const double rev = proc.uiRev.load();
    const float ang = (float) ((rev - std::floor (rev)) * juce::MathConstants<double>::twoPi);

    // strobe dots on the platter rim
    for (int i = 0; i < 90; ++i)
    {
        const float a = (float) strobeAngle + (float) i * juce::MathConstants<float>::twoPi / 90.0f;
        const auto p = juce::Point<float> (kDiscX, kDiscY).getPointOnCircumference (kDiscR + 5.0f, a);
        g.setColour (juce::Colour (0xffb8bcc2).withAlpha (0.75f)); g.fillEllipse (p.x - 1.3f, p.y - 1.3f, 2.6f, 2.6f);
    }

    // the record (spins with the platter)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.addTransform (juce::AffineTransform::rotation (ang, kDiscX, kDiscY));
        g.drawImage (disc, juce::Rectangle<float> (kDiscX - disc.getWidth() * 0.25f, kDiscY - disc.getHeight() * 0.25f, disc.getWidth() * 0.5f, disc.getHeight() * 0.5f));
        const int vc = (int) proc.pv (pid::vinylColor);
        if (vc > 0)
        {
            juce::Path ring; ring.addEllipse (kDiscX - kDiscR, kDiscY - kDiscR, kDiscR * 2, kDiscR * 2);
            ring.addEllipse (kDiscX - kLabelR, kDiscY - kLabelR, kLabelR * 2, kLabelR * 2);
            ring.setUsingNonZeroWinding (false);
            const juce::Colour tints[] = { {}, juce::Colour (0xffd0182c), juce::Colour (0xff1b62d6), juce::Colour (0xffd8a52a), juce::Colour (0xff2a2a2a), juce::Colour (0xffe8eef5) };
            const float alpha[] = { 0, 0.42f, 0.42f, 0.38f, 0.0f, 0.30f };
            g.setColour (tints[vc].withAlpha (alpha[vc])); g.fillPath (ring);
            if (vc == 4)
            {
                juce::Random rnd (1990);
                const juce::Colour sp[] = { pink, cyan, juce::Colour (0xffffd23d), juce::Colours::white };
                for (int i = 0; i < 140; ++i)
                {
                    const float rr = kLabelR + 6 + rnd.nextFloat() * (kDiscR - kLabelR - 10), a = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
                    const auto p = juce::Point<float> (kDiscX, kDiscY).getPointOnCircumference (rr, a);
                    const float s = 1.5f + rnd.nextFloat() * 5.0f;
                    g.setColour (sp[i % 4].withAlpha (0.55f)); g.fillEllipse (p.x - s, p.y - s, s * 2, s * 2);
                }
            }
        }
        if (labelImg.isValid())
        {
            juce::Graphics::ScopedSaveState s2 (g);
            juce::Path clip; clip.addEllipse (kDiscX - kLabelR + 2, kDiscY - kLabelR + 2, (kLabelR - 2) * 2, (kLabelR - 2) * 2);
            g.reduceClipRegion (clip);
            g.drawImage (labelImg, juce::Rectangle<float> (kDiscX - kLabelR, kDiscY - kLabelR, kLabelR * 2, kLabelR * 2), juce::RectanglePlacement::fillDestination);
            g.setColour (juce::Colours::black); g.fillEllipse (kDiscX - 4, kDiscY - 4, 8, 8);
        }
    }
    // cue sticker at 12 o'clock when the needle is on the cue, plus hot-cue dots
    {
        const double spr = proc.getSecondsPerRev();
        for (int i = 0; i < 5; ++i)
        {
            const double c = proc.cues[(size_t) i].load();
            if (c < 0) continue;
            const float a = (float) ((rev - c / spr) * juce::MathConstants<double>::twoPi);
            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::rotation (a, kDiscX, kDiscY));
            if (i == 0)
            {
                auto tape = juce::Rectangle<float> (kDiscX - 5.5f, kDiscY - kDiscR + 14.0f, 11.0f, 34.0f);
                g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRect (tape.translated (1, 1));
                g.setColour (juce::Colour (0xfff2ead2)); g.fillRect (tape);
                g.setColour (pink); g.fillRect (tape.withHeight (4.0f));
            }
            else
            {
                g.setColour (hotColours[i - 1]); g.fillEllipse (kDiscX - 5.0f, kDiscY - kDiscR + 52.0f + (float) i * 3.0f, 10.0f, 10.0f);
            }
        }
    }
    g.drawImage (arm, kArm);

    // left LEDs = input level, right LED pairs = output L/R (darken the unlit ones)
    auto toDb = [] (float v) { return 20.0f * std::log10 (std::max (1e-6f, v)); };
    {
        const float db = toDb (proc.meterIn.load());
        const float ys[] = { 229.5f, 217.5f, 205.5f, 193.5f, 181.5f }; const float th[] = { -36, -20, -10, -4, -0.5f };
        for (int i = 0; i < 5; ++i) if (db < th[i]) { g.setColour (juce::Colours::black.withAlpha (0.72f)); g.fillEllipse (65.25f - 5.5f, ys[i] - 5.5f, 11.0f, 11.0f); }
        const float ysR[] = { 397.5f, 387.0f, 375.75f, 364.5f }; const float thR[] = { -30, -12, -4, -0.5f };
        const float dl = toDb (proc.meterL.load()), dr = toDb (proc.meterR.load());
        for (int i = 0; i < 4; ++i)
        {
            if (dl < thR[i]) { g.setColour (juce::Colours::black.withAlpha (0.72f)); g.fillEllipse (691.5f - 5.0f, ysR[i] - 5.0f, 10.0f, 10.0f); }
            if (dr < thR[i]) { g.setColour (juce::Colours::black.withAlpha (0.72f)); g.fillEllipse (723.0f - 5.0f, ysR[i] - 5.0f, 10.0f, 10.0f); }
        }
    }
    // LCD display next to UPLOAD
    {
        g.setColour (juce::Colour (0xf0071621)); g.fillRoundedRectangle (kDisplay, 3.0f);
        auto rec = waveform.rec;
        juce::String name = rec ? juce::String (rec->name) : juce::String ("NO RECORD");
        const juce::String state = proc.uiArmUp.load() ? "ARM UP" : (proc.uiMotor.load() ? "PLAY" : "HOLD");
        g.setFont (bold (11.5f)); g.setColour (cyan);
        g.drawText (state + "  " + fmtTime (proc.uiPosSec.load()) + "  " + name.toUpperCase(), kDisplay.reduced (5, 0), juce::Justification::centredLeft, true);
    }

    // right panel title
    drawShadowText (g, "TUNSICELODY VIBES", { 784, 12, 300, 30 }, bold (24.0f), cyan, juce::Justification::centredLeft);
    drawShadowText (g, "TURNTABLE  -  VINYL  -  SAMPLER", { 1044, 16, 206, 24 }, bold (12.5f), pink, juce::Justification::centredRight);

    // bottom readouts
    {
        const int rpmIdx = (int) proc.pv (pid::rpm);
        const char* rpmTxt[] = { "33 1/3", "45", "78", "33+45" };
        const double pct = proc.uiPitchPct.load();
        const double cut = (int) proc.pv (pid::recordSize) == 3 ? 45.0 : 100.0 / 3.0;
        const double rpms[] = { 100.0 / 3.0, 45.0, 78.0, 39.0 };
        const double factor = rpms[juce::jlimit (0, 3, rpmIdx)] / cut * (1.0 + pct / 100.0);
        const double st = 12.0 * std::log2 (std::max (1e-4, factor));
        const int semis = (int) std::round (st); const int cents = (int) std::round ((st - semis) * 100.0);
        struct RO { const char* k; juce::String v; float w; };
        RO ro[] = {
            { "RPM", rpmTxt[juce::jlimit (0, 3, rpmIdx)], 70 },
            { "PITCH", (pct >= 0 ? "+" : "") + juce::String (pct, 2) + "%", 92 },
            { "SEMI / CENTS", (semis >= 0 ? "+" : "") + juce::String (semis) + " st  " + (cents >= 0 ? "+" : "") + juce::String (cents) + " c", 118 },
            { "BPM", juce::String (proc.uiBpm.load(), 1), 66 },
            { "TIME", fmtTime (proc.uiPosSec.load()) + " / " + fmtTime (proc.uiLenSec.load()), 150 },
        };
        float x = 46;
        for (auto& r : ro)
        {
            drawShadowText (g, r.k, { x, 598, r.w, 14 }, bold (11.0f), cyan, juce::Justification::centredLeft);
            drawShadowText (g, r.v, { x, 612, r.w + 10, 24 }, bold (17.0f), juce::Colours::white, juce::Justification::centredLeft);
            x += r.w + 12;
        }
        drawShadowText (g, "CROSSFADER", { 46, 668, 100, 22 }, bold (14.0f), juce::Colours::white, juce::Justification::centredLeft);
        // status row
        juce::String st2 = toastFrames > 0 ? toast : proc.status;
        drawShadowText (g, st2, { 46, 708, 520, 26 }, bold (14.0f), juce::Colours::white, juce::Justification::centredLeft);
        juce::String info = "STYLUS DUST " + juce::String (juce::roundToInt (proc.uiDust.load() * 100)) + "%   RECORD DIRT " + juce::String (juce::roundToInt (proc.uiDirt.load() * 100)) + "%   HOST " + juce::String (proc.uiHostBpm.load(), 1) + " BPM";
        if (proc.uiRecording.load()) info = "REC " + juce::String (proc.uiRecSec.load(), 1) + " s   " + info;
        drawShadowText (g, info, { 568, 708, 346, 26 }, bold (12.0f), proc.uiRecording.load() ? pink : cyan, juce::Justification::centredRight);
        drawShadowText (g, "PADS  -  BANK " + juce::String::charToString ("ABCD"[juce::jlimit (0, 3, (int) proc.pv (pid::padBank))]) + "  -  MIDI C3 to D#4",
                        { 1004, 516, 236, 20 }, bold (12.0f), cyan, juce::Justification::centredLeft);
        drawShadowText (g, juce::String::fromUTF8 ("\xc2\xa9 2026 Danvion Michael Grant \xe2\x80\x94 all rights reserved"), { 46, 752, 600, 22 }, bold (12.5f), juce::Colours::white.withAlpha (0.85f), juce::Justification::centredLeft);
        drawShadowText (g, "Drag a file onto the turntable  |  Drag the record to scratch  |  Shift-click the grooves to drop the needle", { 46, 732, 900, 20 }, bold (11.5f), juce::Colours::white.withAlpha (0.7f), juce::Justification::centredLeft);
    }
}

void Content::timerCallback()
{
    const juce::int64 now = juce::Time::getMillisecondCounter();
    const double dt = lastTick == 0 ? 1.0 / 30.0 : juce::jlimit (0.001, 0.2, (now - lastTick) / 1000.0);
    lastTick = now;
    const bool eco = proc.pv (pid::eco) > 0.5f;
    if (eco && getTimerInterval() != 66) startTimerHz (15);
    if (! eco && getTimerInterval() != 33) startTimerHz (30);

    // strobe: dots drift with the speed error vs the selected RPM at 0%
    {
        const double cut = (int) proc.pv (pid::recordSize) == 3 ? 45.0 : 100.0 / 3.0;
        const double rpms[] = { 100.0 / 3.0, 45.0, 78.0, 39.0 };
        const double actual = proc.uiSpeed.load() * cut / 60.0, nominal = rpms[juce::jlimit (0, 3, (int) proc.pv (pid::rpm))] / 60.0;
        strobeAngle += (std::abs (proc.uiSpeed.load()) > 0.3 ? (actual - nominal) * 4.0 : actual) * dt * juce::MathConstants<double>::twoPi;
    }
    // keyboard flick scratches
    if (flickFrames > 0)
    {
        handRev += keyFlick * 0.05 * proc.pv (pid::dragSens);
        proc.handRev = handRev;
        if (--flickFrames == 0) proc.handActive = false;
    }
    bPlay->setToggleState (proc.uiMotor.load() && ! proc.uiArmUp.load(), juce::dontSendNotification);
    bPause->setToggleState (! proc.uiMotor.load() && ! proc.uiArmUp.load(), juce::dontSendNotification);
    bStop->setToggleState (proc.uiArmUp.load(), juce::dontSendNotification);
    const int rpmIdx = (int) proc.pv (pid::rpm);
    for (int i = 0; i < 4; ++i) bRpm[i]->setToggleState (i == rpmIdx, juce::dontSendNotification);
    for (int i = 0; i < 4; ++i) bHot[i]->setToggleState (proc.cues[(size_t) i + 1].load() >= 0, juce::dontSendNotification);
    bCue->setToggleState (proc.cues[0].load() >= 0, juce::dontSendNotification);
    bRec->setToggleState (proc.uiRecording.load(), juce::dontSendNotification);
    for (int i = 0; i < 16; ++i)
    {
        const float lv = proc.padAct[(size_t) i].load();
        if (std::abs (lv - pads[i]->level) > 0.02f) { pads[i]->level = lv; pads[i]->repaint(); }
    }
    auto rec = proc.getRecord();
    if (rec != waveform.rec) { waveform.rec = rec; }
    if (proc.labelPath != labelImgPath)
    {
        labelImgPath = proc.labelPath;
        labelImg = labelImgPath.isNotEmpty() ? juce::ImageFileFormat::loadFrom (juce::File (labelImgPath)) : juce::Image();
    }
    if (toastFrames > 0) --toastFrames;
    waveform.repaint();
    repaint (0, 0, 768, 512);
    repaint (30, 594, 940, 160);
    repaint (1000, 512, 250, 30);
}

void Content::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (! inDisc (e.position)) return;
    if (e.mods.isShiftDown() || e.mods.isPopupMenu())
    {
        const float r = e.position.getDistanceFrom ({ kDiscX, kDiscY });
        const double frac = juce::jlimit (0.0, 1.0, (double) ((kDiscR - 6.0f - r) / (kDiscR - 6.0f - kLabelR - 4.0f)));
        proc.pushCommand (TunsicelodyProcessor::cNeedleDrop, frac);
        return;
    }
    scratching = true;
    handRev = proc.uiRev.load();
    proc.handRev = handRev;
    proc.handActive = true;
    lastAngle = std::atan2 (e.position.y - kDiscY, e.position.x - kDiscX);
}

void Content::mouseDrag (const juce::MouseEvent& e)
{
    if (! scratching) return;
    const float a = std::atan2 (e.position.y - kDiscY, e.position.x - kDiscX);
    float d = a - lastAngle;
    while (d > juce::MathConstants<float>::pi) d -= juce::MathConstants<float>::twoPi;
    while (d < -juce::MathConstants<float>::pi) d += juce::MathConstants<float>::twoPi;
    handRev += d / juce::MathConstants<double>::twoPi * proc.pv (pid::dragSens);
    proc.handRev = handRev;
    lastAngle = a;
}

void Content::mouseUp (const juce::MouseEvent&)
{
    if (scratching) { scratching = false; proc.handActive = false; }
}

bool Content::keyPressed (const juce::KeyPress& k)
{
    const auto c = juce::CharacterFunctions::toLowerCase (k.getTextCharacter());
    if (k == juce::KeyPress::spaceKey) { proc.pushCommand (TunsicelodyProcessor::cPlayPause); return true; }
    if (c >= '1' && c <= '4') { proc.pushCommand (TunsicelodyProcessor::cHotCue, (double) (c - '0')); return true; }
    if (c == 's') { proc.pushCommand (TunsicelodyProcessor::cSpinback); return true; }
    if (c == 'z' || c == 'x')
    {
        keyFlick = c == 'x' ? 1 : -1; flickFrames = 4;
        handRev = proc.uiRev.load(); proc.handRev = handRev; proc.handActive = true;
        return true;
    }
    return k.isKeyCode (juce::KeyPress::leftKey) || k.isKeyCode (juce::KeyPress::rightKey) || c == 'c';
}

bool Content::keyStateChanged (bool)
{
    const bool l = juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::leftKey), r = juce::KeyPress::isKeyCurrentlyDown (juce::KeyPress::rightKey);
    proc.nudge = r ? 1 : (l ? -1 : 0);
    const bool cDown = juce::KeyPress::isKeyCurrentlyDown ('c') || juce::KeyPress::isKeyCurrentlyDown ('C');
    if ((proc.pv (pid::transform) > 0.5f) != cDown) proc.setParam (pid::transform, cDown ? 1.0f : 0.0f);
    return l || r || cDown;
}

void Content::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& path : files)
    {
        const juce::File f (path);
        if (f.hasFileExtension ("png;jpg;jpeg;gif")) { proc.labelPath = f.getFullPathName(); toast = "Label art set"; toastFrames = 60; return; }
        juce::String err;
        if (proc.loadAudioFile (f, err)) { toast = "Pressed " + f.getFileName() + " to vinyl"; toastFrames = 75; return; }
        toast = err; toastFrames = 120;
    }
}

void Content::chooseFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a record", juce::File(), "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::String err;
        if (proc.loadAudioFile (f, err)) { toast = "Pressed " + f.getFileName() + " to vinyl"; toastFrames = 75; }
        else { toast = err; toastFrames = 120; }
    });
}

void Content::chooseLabel()
{
    chooser = std::make_unique<juce::FileChooser> ("Centre label artwork", juce::File(), "*.png;*.jpg;*.jpeg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f.existsAsFile()) proc.labelPath = f.getFullPathName();
    });
}

void Content::exportChops()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the chops", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) {
        const auto dir = fc.getResult();
        if (! dir.isDirectory()) return;
        const auto out = dir.getChildFile ("dmgrant-chops-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"));
        int n = 0;
        if (proc.exportChops (out, n)) { toast = "Exported " + juce::String (n) + " chops to " + out.getFileName(); out.revealToUser(); }
        else toast = "Nothing to export yet";
        toastFrames = 120;
    });
}

void Content::tapTempo()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! taps.empty() && now - taps.back() > 2000.0) taps.clear();
    taps.push_back (now);
    if (taps.size() > 8) taps.erase (taps.begin());
    if (taps.size() >= 2)
    {
        const double avg = (taps.back() - taps.front()) / (double) (taps.size() - 1);
        const double bpm = juce::jlimit (40.0, 240.0, 60000.0 / avg);
        proc.setParam (pid::sourceBpm, (float) bpm);
        toast = "Tap tempo: " + juce::String (bpm, 1) + " BPM"; toastFrames = 60;
    }
}

// ============================================================== Editor
TunsicelodyEditor::TunsicelodyEditor (TunsicelodyProcessor& p) : AudioProcessorEditor (&p), proc (p), content (p)
{
    addAndMakeVisible (content);
    content.setBounds (0, 0, baseW, baseH);
    setResizable (true, true);
    setResizeLimits (baseW / 2, baseH / 2, baseW * 2, baseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) baseW / baseH);
    setSize (1120, 700);
    startTimerHz (2);
    timerCallback();
}

TunsicelodyEditor::~TunsicelodyEditor() { stopTimer(); }

void TunsicelodyEditor::resized()
{
    const float s = (float) getWidth() / (float) baseW;
    content.setTransform (juce::AffineTransform::scale (s));
}

void TunsicelodyEditor::timerCallback()
{
    const bool want = proc.pv (pid::tooltips) > 0.5f;
    if (want && tips == nullptr) { tips = std::make_unique<juce::TooltipWindow> (&content, 600); }
    if (! want && tips != nullptr) tips.reset();
}
