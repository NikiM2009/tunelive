#include "PluginEditor.h"

using juce::Colour; using juce::Graphics; using juce::Rectangle;

/* ---------------- Look & Feel ---------------- */
Look::Look()
{
    setColour (juce::ComboBox::backgroundColourId, col::panel2);
    setColour (juce::ComboBox::outlineColourId, col::border);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::arrowColourId, col::muted);
    setColour (juce::PopupMenu::backgroundColourId, col::panel2);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::acc.withAlpha (.25f));
    setColour (juce::Label::textColourId, col::muted);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::acc);
    setColour (juce::ToggleButton::tickDisabledColourId, col::muted);
}

void Look::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) / 2.f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path bg, fg;
    bg.addCentredArc (c.x, c.y, r, r, 0.f, a0, a1, true);
    fg.addCentredArc (c.x, c.y, r, r, 0.f, a0, ang, true);
    g.setColour (Colour (0xff252d3d));
    g.strokePath (bg, juce::PathStrokeType (5.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::acc.withAlpha (.25f));
    g.strokePath (fg, juce::PathStrokeType (9.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::acc);
    g.strokePath (fg, juce::PathStrokeType (5.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const juce::Point<float> d (std::sin (ang), -std::cos (ang));
    g.setColour (juce::Colours::white);
    g.drawLine (juce::Line<float> (c + d * (r * .3f), c + d * (r * .72f)), 2.5f);
}

/* ---------------- Pitch-Roll ---------------- */
static juce::String noteName (double m)
{
    const int r = (int) std::lround (m);
    return AutotuneProcessor::noteNames[((r % 12) + 12) % 12] + juce::String ((int) std::floor (r / 12.0) - 1);
}
static juce::String centsText (double m)
{
    const int c = (int) std::lround ((m - std::round (m)) * 100.0);
    return (c > 0 ? "+" : "") + juce::String (c) + " ct";
}

PitchRoll::PitchRoll (AutotuneProcessor& p) : proc (p)
{
    hm.fill (std::nanf ("")); hc.fill (std::nanf ("")); ht.fill (std::nanf (""));
    startTimerHz (30);
}

void PitchRoll::timerCallback()
{
    PitchFrame f;
    bool any = false;
    while (proc.popFrame (f))
    {
        head = (head + 1) % HL;
        hm[(size_t) head] = f.m > 0 ? f.m : std::nanf ("");
        hc[(size_t) head] = f.m > 0 ? f.c : std::nanf ("");
        ht[(size_t) head] = f.m > 0 ? f.tn : std::nanf ("");
        cur = f; any = true;
        pin = juce::jmax (pin, f.inPk); pout = juce::jmax (pout, f.outPk);
    }
    if (any && cur.m > 0) yc += (cur.m - yc) * .25f;
    repaint();
}

void PitchRoll::paint (Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRoundedRectangle (area, 14.f);

    // Anzeige-Kacheln
    auto top = area.reduced (12.f).removeFromTop (64.f);
    const bool v = cur.m > 0;
    auto tile = [&] (Rectangle<float> r, const juce::String& title, const juce::String& big, const juce::String& small, Colour c)
    {
        g.setColour (col::panel2); g.fillRoundedRectangle (r, 10.f);
        g.setColour (col::muted); g.setFont (juce::FontOptions (10.f)); g.drawText (title.toUpperCase(), r.reduced (10.f, 5.f).removeFromTop (12.f), juce::Justification::left);
        g.setColour (c); g.setFont (juce::FontOptions (28.f, juce::Font::bold)); g.drawText (big, r.reduced (10.f, 0.f).withTrimmedTop (14.f).withHeight (32.f), juce::Justification::left);
        g.setColour (col::muted); g.setFont (juce::FontOptions (11.f)); g.drawText (small, r.reduced (10.f, 4.f).removeFromBottom (12.f), juce::Justification::left);
    };
    const float tw = (top.getWidth() - 30.f) / 4.2f;
    tile (top.removeFromLeft (tw), "Gesungen", v ? noteName (cur.m) : juce::String::fromUTF8 ("–"), v ? centsText (cur.m) : "", col::text); top.removeFromLeft (10.f);
    tile (top.removeFromLeft (tw), "Ziel", v ? noteName (cur.tn) : juce::String::fromUTF8 ("–"), "Zielton", col::orange); top.removeFromLeft (10.f);
    tile (top.removeFromLeft (tw), "Korrigiert", v ? noteName (cur.c) : juce::String::fromUTF8 ("–"), v ? centsText (cur.c) : "", col::acc); top.removeFromLeft (10.f);
    {   // Nadel
        auto r = top; g.setColour (col::panel2); g.fillRoundedRectangle (r, 10.f);
        auto bar = r.reduced (14.f, 0.f).withHeight (8.f).withCentre ({ r.getCentreX(), r.getCentreY() - 4.f });
        juce::ColourGradient gr (col::red.withAlpha (.35f), bar.getX(), 0, col::red.withAlpha (.35f), bar.getRight(), 0, false);
        gr.addColour (.42, juce::Colour (0x553ddc84)); gr.addColour (.58, juce::Colour (0x553ddc84));
        g.setGradientFill (gr); g.fillRoundedRectangle (bar, 4.f);
        const float dev = v ? juce::jlimit (-.5f, .5f, cur.m - cur.tn) : 0.f;
        g.setColour (juce::Colours::white); g.fillRoundedRectangle (Rectangle<float> (4.f, 18.f).withCentre ({ bar.getCentreX() + dev * bar.getWidth(), bar.getCentreY() }), 2.f);
        g.setColour (col::muted); g.setFont (juce::FontOptions (10.f));
        g.drawText ("ABWEICHUNG   -50 ct  |  0  |  +50 ct", r.reduced (10.f, 5.f).removeFromBottom (12.f), juce::Justification::centred);
    }

    // Roll
    auto roll = area.reduced (12.f).withTrimmedTop (76.f).withTrimmedBottom (26.f);
    const float gut = 44.f;
    g.saveState(); g.reduceClipRegion (roll.toNearestInt());
    g.setColour (Colour (0xff0c1017)); g.fillRect (roll);
    const float lo = yc - 9.5f, hi = yc + 9.5f, rowH = roll.getHeight() / (hi - lo);
    auto Y = [&] (float m) { return roll.getBottom() - (m - lo) / (hi - lo) * roll.getHeight(); };
    const auto mask = proc.effectiveMask();
    for (int m = (int) std::floor (lo) - 1; m <= (int) hi + 1; ++m)
    {
        const int pc = ((m % 12) + 12) % 12;
        const bool blk = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const float y = Y ((float) m + .5f);
        g.setColour (blk ? Colour (0xff141923) : Colour (0xffcfd6e4)); g.fillRect (roll.getX(), y, gut - 1.f, rowH - 1.f);
        if (mask[(size_t) pc])
        {
            g.setColour (col::acc); g.fillRect (roll.getX() + gut - 5.f, y, 4.f, rowH - 1.f);
            g.setColour (col::acc.withAlpha (.07f)); g.fillRect (roll.getX() + gut, y, roll.getWidth() - gut, rowH - 1.f);
        }
        if (pc == 0) { g.setColour (Colour (0xff334455)); g.setFont (juce::FontOptions (10.f)); g.drawText ("C" + juce::String (m / 12 - 1), (int) roll.getX() + 4, (int) y, 30, (int) rowH, juce::Justification::centredLeft); }
    }
    g.setColour (Colour (0xff1b2230));
    for (int m = (int) std::ceil (lo); m <= (int) hi; ++m) g.drawHorizontalLine ((int) Y ((float) m), roll.getX() + gut, roll.getRight());

    auto curve = [&] (const std::array<float, HL>& a, Colour c, float th)
    {
        juce::Path p; bool on = false;
        for (int i = 0; i < HL; ++i)
        {
            const float val = a[(size_t) ((head + 1 + i) % HL)];
            if (std::isnan (val)) { on = false; continue; }
            const float x = roll.getX() + gut + (float) i / (HL - 1) * (roll.getWidth() - gut), y = Y (val);
            if (on) p.lineTo (x, y); else { p.startNewSubPath (x, y); on = true; }
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    curve (ht, juce::Colours::white.withAlpha (.35f), 2.f);
    curve (hm, col::orange, 2.f);
    curve (hc, col::acc.withAlpha (.25f), 8.f);
    curve (hc, col::acc, 3.f);
    g.restoreState();

    // Pegel
    auto meters = area.reduced (12.f).removeFromBottom (18.f);
    auto bar = [&] (Rectangle<float> r, float peak, const juce::String& l)
    {
        g.setColour (col::muted); g.setFont (juce::FontOptions (10.f)); g.drawText (l, r.removeFromLeft (28.f), juce::Justification::left);
        const float db = peak > 1e-4f ? 20.f * std::log10 (peak) : -60.f, f = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        for (int i = 0; i < 40; ++i)
        {
            const bool on = (float) i / 40.f < f;
            g.setColour (on ? (i > 35 ? col::red : i > 28 ? col::orange : col::acc) : Colour (0xff1b2230));
            g.fillRect (r.getX() + (float) i * (r.getWidth() / 40.f), r.getY() + 4.f, r.getWidth() / 40.f - 1.5f, 10.f);
        }
    };
    bar (meters.removeFromLeft (meters.getWidth() / 2 - 8.f), pin, "IN"); meters.removeFromLeft (16.f); bar (meters, pout, "OUT");
    pin *= .8f; pout *= .8f;
}

/* ---------------- Klaviatur ---------------- */
Rectangle<float> KeyboardComp::keyRect (int pc) const
{
    const float w = (float) getWidth() / 7.f, h = (float) getHeight();
    static const int white[7] = { 0, 2, 4, 5, 7, 9, 11 };
    for (int i = 0; i < 7; ++i) if (white[i] == pc) return { (float) i * w, 0.f, w, h };
    int left = 0;   // Index der weißen Taste links vom Obertasten-Paar
    switch (pc) { case 1: left = 0; break; case 3: left = 1; break; case 6: left = 3; break; case 8: left = 4; break; default: left = 5; break; }
    return { (float) (left + 1) * w - w * .3f, 0.f, w * .6f, h * .62f };
}

void KeyboardComp::paint (Graphics& g)
{
    const auto m = proc.effectiveMask();
    static const int white[7] = { 0, 2, 4, 5, 7, 9, 11 }, black[5] = { 1, 3, 6, 8, 10 };
    for (int pc : white)
    {
        auto r = keyRect (pc).reduced (.5f);
        g.setColour (m[(size_t) pc] ? col::acc : Colour (0xffd9dfeb)); g.fillRect (r);
        g.setColour (Colour (0xff9aa4b8)); g.drawRect (r, 1.f);
        g.setColour (m[(size_t) pc] ? Colour (0xff04110e) : Colour (0xff55607a)); g.setFont (juce::FontOptions (10.f));
        g.drawText (AutotuneProcessor::noteNames[pc], r.removeFromBottom (16.f), juce::Justification::centred);
    }
    for (int pc : black)
    {
        auto r = keyRect (pc);
        g.setColour (m[(size_t) pc] ? Colour (0xff0fb89c) : Colour (0xff141923)); g.fillRoundedRectangle (r, 3.f);
        g.setColour (juce::Colours::black); g.drawRoundedRectangle (r, 3.f, 1.f);
    }
}

void KeyboardComp::mouseDown (const juce::MouseEvent& e)
{
    static const int order[12] = { 1, 3, 6, 8, 10, 0, 2, 4, 5, 7, 9, 11 };   // Schwarze zuerst
    for (int pc : order)
        if (keyRect (pc).contains (e.position))
        {
            auto m = proc.effectiveMask();
            m[(size_t) pc] = ! m[(size_t) pc];
            for (int i = 0; i < 12; ++i)
                if (auto* p = proc.apvts.getParameter ("n" + juce::String (i))) p->setValueNotifyingHost (m[(size_t) i] ? 1.f : 0.f);
            if (auto* sc = proc.apvts.getParameter ("scale")) sc->setValueNotifyingHost (sc->convertTo0to1 (6.f));
            repaint();
            return;
        }
}

/* ---------------- Editor ---------------- */
AutotuneEditor::AutotuneEditor (AutotuneProcessor& p)
    : AudioProcessorEditor (p), proc (p), roll (p), kb (p)
{
    setLookAndFeel (&look);
    setSize (1040, 660);
    addAndMakeVisible (roll); addAndMakeVisible (kb);

    auto knob = [this] (juce::Slider& s, juce::Label& l, const juce::String& title, const juce::String& suffix, int dec)
    {
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 18);
        s.setTextValueSuffix (suffix); s.setNumDecimalPlacesToDisplay (dec);
        l.setText (title.toUpperCase(), juce::dontSendNotification); l.setJustificationType (juce::Justification::centred);
        l.setFont (juce::FontOptions (10.f));
        addAndMakeVisible (s); addAndMakeVisible (l);
    };
    knob (sRt, lRt, "Retune", " ms", 0);   knob (sFlex, lFlex, "Flex-Tune", " ct", 0); knob (sVib, lVib, "Vibrato", " %", 0);
    knob (sStr, lStr, juce::String::fromUTF8 ("Stärke"), " %", 0);  knob (sMix, lMix, "Mix", " %", 0);          knob (sRef, lRef, "Ref. A", " Hz", 1);
    auto& a = proc.apvts;
    aRt = std::make_unique<SA> (a, "rt", sRt);   aFlex = std::make_unique<SA> (a, "flex", sFlex); aVib = std::make_unique<SA> (a, "vib", sVib);
    aStr = std::make_unique<SA> (a, "str", sStr); aMix = std::make_unique<SA> (a, "mix", sMix);    aRef = std::make_unique<SA> (a, "ref", sRef);

    cKey.addItemList (AutotuneProcessor::noteNames, 1);
    cScale.addItemList ({ "Dur", "Moll", "Pentatonik Dur", "Pentatonik Moll", "Blues", "Chromatisch", "Eigene Auswahl" }, 1);
    cVoice.addItemList ({ "Bass (70 Hz)", "Bariton (85 Hz)", "Tenor (100 Hz)", "Alt (120 Hz)", "Sopran (160 Hz)" }, 1);
    for (auto* c : { &cKey, &cScale, &cVoice, &cPreset }) addAndMakeVisible (*c);
    aKey = std::make_unique<CA> (a, "key", cKey); aScale = std::make_unique<CA> (a, "scale", cScale); aVoice = std::make_unique<CA> (a, "voice", cVoice);

    cPreset.setTextWhenNothingSelected (juce::String::fromUTF8 ("Preset wählen …"));
    cPreset.addItemList (juce::StringArray { juce::String::fromUTF8 ("Natürlich"), "Pop-Gesang", "Hart (T-Pain)", "Sanft & subtil" }, 1);
    cPreset.onChange = [this]
    {
        struct P { float rt, fx, vb, sg, mx; };
        static const P pr[4] = { { 120, 15, 100, 90, 100 }, { 40, 6, 80, 100, 100 }, { 0, 0, 0, 100, 100 }, { 220, 25, 100, 70, 100 } };
        const int i = cPreset.getSelectedItemIndex(); if (i < 0) return;
        setParam ("rt", pr[i].rt); setParam ("flex", pr[i].fx); setParam ("vib", pr[i].vb); setParam ("str", pr[i].sg); setParam ("mix", pr[i].mx);
    };
    addAndMakeVisible (bypass); aBypass = std::make_unique<BA> (a, "bypass", bypass);
    latency.setFont (juce::FontOptions (11.f)); latency.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (latency);
    startTimerHz (10);
}

AutotuneEditor::~AutotuneEditor() { setLookAndFeel (nullptr); }

void AutotuneEditor::setParam (const juce::String& id, float plain)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
}

void AutotuneEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::panel); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (12.f).removeFromTop (52.f), 14.f);
    g.setColour (col::acc); g.fillRoundedRectangle (Rectangle<float> (24.f, 26.f, 22.f, 22.f), 7.f);
    g.setColour (col::text); g.setFont (juce::FontOptions (16.f, juce::Font::bold));
    g.drawText ("AUTOTUNE", 56, 22, 100, 30, juce::Justification::left);
    g.setColour (col::acc); g.drawText ("LIVE", 146, 22, 60, 30, juce::Justification::left);
    auto right = getLocalBounds().toFloat().reduced (12.f).withTrimmedTop (64.f).removeFromRight (352.f);
    g.setColour (col::panel); g.fillRoundedRectangle (right, 14.f);
    g.setColour (col::muted); g.setFont (juce::FontOptions (10.f));
    g.drawText ("TONART & SKALA", (int) right.getX() + 14, (int) right.getY() + 284, 200, 14, juce::Justification::left);
}

void AutotuneEditor::resized()
{
    auto all = getLocalBounds().reduced (12);
    auto head = all.removeFromTop (52).reduced (14, 10);
    head.removeFromLeft (190);
    latency.setBounds (head.removeFromRight (230));
    bypass.setBounds (head.removeFromRight (90));
    cVoice.setBounds (head.removeFromRight (150).reduced (4, 0));
    cPreset.setBounds (head.removeFromRight (160).reduced (4, 0));
    all.removeFromTop (12);
    auto right = all.removeFromRight (352);
    all.removeFromRight (12);
    roll.setBounds (all);

    auto r = right.reduced (14, 10);
    const int cw = r.getWidth() / 3, ch = 134;
    juce::Slider* ss[6] = { &sRt, &sFlex, &sVib, &sStr, &sMix, &sRef };
    juce::Label* ls[6] = { &lRt, &lFlex, &lVib, &lStr, &lMix, &lRef };
    for (int i = 0; i < 6; ++i)
    {
        auto cell = Rectangle<int> (r.getX() + (i % 3) * cw, r.getY() + (i / 3) * ch, cw, ch);
        ls[i]->setBounds (cell.removeFromTop (16));
        ss[i]->setBounds (cell);
    }
    auto lower = r.withTrimmedTop (2 * ch + 26);
    auto combos = lower.removeFromTop (30);
    cKey.setBounds (combos.removeFromLeft (80)); combos.removeFromLeft (8); cScale.setBounds (combos);
    lower.removeFromTop (12);
    kb.setBounds (lower.removeFromTop (110));
}
