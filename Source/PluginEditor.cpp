#include "PluginEditor.h"

namespace
{
    // Teintes : Found (gris strié) -> Bad Mood (rouge, soleil orangé)
    const juce::Colour foundBody   { 0xff5d6066 };
    const juce::Colour badBody     { 0xffd92d4c };
    const juce::Colour foundStripe { 0xff474a50 };
    const juce::Colour badStripe   { 0xffb51f5e };
    const juce::Colour foundSun    { 0xffb9bcc2 };
    const juce::Colour badSun      { 0xfff5a623 };
    const juce::Colour foundAccent { 0xffeeeeee };
    const juce::Colour badAccent   { 0xfff2d03b };

    const juce::Colour cleanBody   { 0xffe9e3d5 };
    const juce::Colour cleanStripe { 0xffd3cbb8 };
    const juce::Colour cleanSun    { 0xff3a6fd0 };
    const juce::Colour cleanAccent { 0xff2f5fb8 };

    // Mood 0 = Clean, 0.5 = Found, 1 = Bad Mood
    juce::Colour tri (juce::Colour c, juce::Colour f, juce::Colour b, float m)
    {
        return m < 0.5f ? c.interpolatedWith (f, m * 2.0f) : f.interpolatedWith (b, (m - 0.5f) * 2.0f);
    }

    juce::Font labelFont (float size, bool bold)
    {
        auto opts = juce::FontOptions (size).withKerningFactor (0.12f);
        if (bold) opts = opts.withStyle ("Bold");
        return juce::Font (opts);
    }
}

//==============================================================================
void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider&)
{
    auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    auto r = area.withSizeKeepingCentre (size, size);
    const auto c = r.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // arc de valeur
    juce::Path track, value;
    const float arcR = size * 0.5f;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.strokePath (track, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (accent.withAlpha (0.9f));
    g.strokePath (value, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // ombre
    auto knob = r.reduced (size * 0.1f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (knob.translated (0.0f, 3.0f).expanded (1.0f));

    // corps noir, léger reflet
    juce::ColourGradient grad (juce::Colour (0xff3a3a3c), knob.getCentreX() - knob.getWidth() * 0.25f,
                               knob.getY(), juce::Colour (0xff0d0d0e), knob.getCentreX(), knob.getBottom(), true);
    g.setGradientFill (grad);
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xff050505));
    g.drawEllipse (knob, 1.2f);

    // crantage
    const float kr = knob.getWidth() * 0.5f;
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    for (int i = 0; i < 36; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 36.0f;
        g.drawLine (c.x + std::sin (a) * kr * 0.86f, c.y - std::cos (a) * kr * 0.86f,
                    c.x + std::sin (a) * kr * 0.98f, c.y - std::cos (a) * kr * 0.98f, 1.0f);
    }

    // index
    juce::Path ptr;
    ptr.addRoundedRectangle (-1.8f, -kr * 0.92f, 3.6f, kr * 0.5f, 1.8f);
    g.setColour (accent);
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

//==============================================================================
GlueEditor::GlueEditor (GlueProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    const char* ids[]   = { "glue", "grit", "mood", "sag", "tone", "physics", "mix", "output", "spread" };
    const char* names[] = { "GLUE", "GRIT", "MOOD", "SAG", "TONE", "PHYSICS", "MIX", "OUTPUT", "SPREAD" };
    const char* subs[]  = { "SQUASH", "PRE DRIVE", "CLEAN > BAD", "COLLAPSE", "DARKNESS", "SPRING", "BLEND", "LEVEL", "L / R" };
    const double defaults[] = { 50, 0, 50, 0, 50, 30, 100, 0, 70 };

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.name = names[i];
        k.sub = subs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k.slider.setLookAndFeel (&lnf);
        k.slider.setDoubleClickReturnValue (true, defaults[i]);
        k.slider.onValueChange = [this] { repaint(); };
        k.slider.onDragStart = [this] { repaint(); };
        k.slider.onDragEnd = [this] { repaint(); };
        addAndMakeVisible (k.slider);
        k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, ids[i], k.slider);
    }

    setSize (420, 560);
    startTimerHz (30);
}

GlueEditor::~GlueEditor()
{
    for (auto& k : knobs)
        k.slider.setLookAndFeel (nullptr);
}

float GlueEditor::moodAmount() const
{
    return (float) knobs[2].slider.getValue() / 100.0f;
}

void GlueEditor::resized()
{
    body = getLocalBounds().toFloat().reduced (12.0f, 10.0f);

    const float kSize = 76.0f;
    const float colW = body.getWidth() / 4.0f;
    const float rows[] = { body.getY() + 22.0f, body.getY() + 152.0f };
    for (int i = 0; i < 8; ++i)
    {
        const int row = i / 4, col = i % 4;
        const float cx = body.getX() + colW * ((float) col + 0.5f);
        knobs[(size_t) i].slider.setBounds (juce::Rectangle<float> (kSize, kSize)
                                                .withCentre ({ cx, rows[row] + kSize * 0.5f })
                                                .toNearestInt());
    }
    // petit bouton Spread, à droite au-dessus du soleil
    knobs[8].slider.setBounds (juce::Rectangle<float> (46.0f, 46.0f)
                                   .withCentre ({ body.getRight() - 44.0f, body.getY() + 300.0f })
                                   .toNearestInt());

    sun = juce::Rectangle<float> (230.0f, 230.0f).withCentre ({ body.getCentreX(), body.getBottom() - 150.0f });
    led = juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ body.getCentreX(), body.getY() + 286.0f });
    textureMood = -1.0f;
}

void GlueEditor::rebuildTexture()
{
    const float m = moodAmount();
    const float scale = 2.0f;   // rendu net sur écrans haute densité
    texture = juce::Image (juce::Image::ARGB, (int) (getWidth() * scale), (int) (getHeight() * scale), true);
    juce::Graphics g (texture);
    g.addTransform (juce::AffineTransform::scale (scale));

    const auto bodyCol = tri (cleanBody, foundBody, badBody, m);
    const auto stripeCol = tri (cleanStripe, foundStripe, badStripe, m);
    const auto sunCol = tri (cleanSun, foundSun, badSun, m);

    // boîtier
    juce::Path shape;
    shape.addRoundedRectangle (body, 18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (body.translated (0.0f, 4.0f), 18.0f);
    g.setColour (bodyCol);
    g.fillPath (shape);

    // lignes ondulées façon moiré, plus agitées quand Mood monte
    g.saveState();
    g.reduceClipRegion (shape);
    g.setColour (stripeCol.withAlpha (0.55f));
    const float amp = 1.5f + 3.0f * juce::jmax (0.0f, m * 2.0f - 1.0f);
    for (float y = body.getY() - 10.0f; y < body.getBottom() + 10.0f; y += 3.2f)
    {
        juce::Path line;
        const float ph = std::sin (y * 0.045f) * 3.0f;
        bool first = true;
        for (float x = body.getX(); x <= body.getRight(); x += 3.0f)
        {
            const float yy = y + amp * std::sin (x * 0.06f + ph) * std::sin (y * 0.013f + x * 0.004f);
            if (first) line.startNewSubPath (x, yy); else line.lineTo (x, yy);
            first = false;
        }
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    // soleil : cercle de lignes ondulées plus denses
    juce::Path sunPath;
    sunPath.addEllipse (sun);
    g.reduceClipRegion (sunPath);
    g.setColour (bodyCol.darker (0.15f));
    g.fillEllipse (sun);
    g.setColour (sunCol.withAlpha (0.85f));
    for (float y = sun.getY(); y < sun.getBottom(); y += 2.6f)
    {
        juce::Path line;
        const float ph = std::cos (y * 0.07f) * 4.0f;
        bool first = true;
        for (float x = sun.getX(); x <= sun.getRight(); x += 2.5f)
        {
            const float yy = y + (2.0f + 4.0f * juce::jmax (0.0f, m * 2.0f - 1.0f)) * std::sin (x * 0.09f + ph);
            if (first) line.startNewSubPath (x, yy); else line.lineTo (x, yy);
            first = false;
        }
        g.strokePath (line, juce::PathStrokeType (1.1f));
    }
    g.restoreState();

    // liseré
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.strokePath (shape, juce::PathStrokeType (1.5f));

    // jacks latéraux
    g.setColour (juce::Colour (0xff1c1c1e));
    for (float yy : { body.getY() + 300.0f, body.getY() + 380.0f })
    {
        g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 30.0f).withCentre ({ body.getX() - 2.0f, yy }), 2.0f);
        g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 30.0f).withCentre ({ body.getRight() + 2.0f, yy }), 2.0f);
    }

    textureMood = m;
}

void GlueEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff141416));

    const float m = moodAmount();
    if (std::abs (m - textureMood) > 0.005f || ! texture.isValid())
        rebuildTexture();
    g.drawImage (texture, getLocalBounds().toFloat());

    const auto accent = tri (cleanAccent, foundAccent, badAccent, m);
    const auto ink = juce::Colours::black.interpolatedWith (juce::Colours::white, juce::jlimit (0.0f, 1.0f, m * 2.0f));
    if (lnf.accent != accent)
    {
        lnf.accent = accent;
        for (auto& k : knobs) k.slider.repaint();
    }

    // étiquettes
    for (auto& k : knobs)
    {
        auto b = k.slider.getBounds().toFloat();
        const bool small = b.getWidth() < 60.0f;
        auto labelArea = juce::Rectangle<float> (b.getCentreX() - 55.0f, b.getBottom() + (small ? 0.0f : 2.0f), 110.0f, 16.0f);
        g.setColour (ink.withAlpha (0.92f));
        g.setFont (labelFont (small ? 10.0f : 12.5f, true));
        g.drawText (k.name, labelArea, juce::Justification::centred);

        juce::String sub = k.sub;
        if (k.slider.isMouseButtonDown() || k.slider.isMouseOver())
            sub = k.name == "OUTPUT" ? juce::String (k.slider.getValue(), 1) + " dB"
                                     : juce::String (juce::roundToInt (k.slider.getValue()));
        g.setColour (ink.withAlpha (0.6f));
        g.setFont (labelFont (small ? 7.5f : 8.5f, false));
        g.drawText (sub, labelArea.translated (0.0f, small ? 11.0f : 13.0f), juce::Justification::centred);
    }

    // LED de réduction de gain
    const auto ledCol = juce::Colour (0xffff3b30);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (led.expanded (2.0f));
    g.setColour (ledCol.withMultipliedBrightness (0.25f + 0.75f * ledLevel));
    g.fillEllipse (led);
    if (ledLevel > 0.05f)
    {
        g.setColour (ledCol.withAlpha (0.35f * ledLevel));
        g.fillEllipse (led.expanded (6.0f * ledLevel));
    }

    // titre et marque
    g.setColour (juce::Colours::white.withAlpha (0.95f));
    g.setFont (labelFont (54.0f, true));
    g.drawText ("GLUE", sun.withSizeKeepingCentre (body.getWidth(), 60.0f), juce::Justification::centred);
    g.setColour (ink.withAlpha (0.75f));
    g.setFont (labelFont (11.0f, true));
    g.drawText ("DIETCOKE AUDIO", juce::Rectangle<float> (body.getX(), body.getBottom() - 28.0f, body.getWidth(), 16.0f),
                juce::Justification::centred);
}

void GlueEditor::timerCallback()
{
    const float gr = proc.grMeterDb.load();
    const float target = juce::jlimit (0.0f, 1.0f, gr / 18.0f);
    const float next = ledLevel + (target - ledLevel) * (target > ledLevel ? 0.6f : 0.15f);
    if (std::abs (next - ledLevel) > 0.005f)
    {
        ledLevel = next;
        repaint (led.expanded (10.0f).toNearestInt());
    }
}
