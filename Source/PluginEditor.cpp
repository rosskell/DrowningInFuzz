#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
const juce::Colour cream { 0xffffe6b6 }, amber { 0xffffb247 }, recess { 0xff210f23 };

juce::Font lettering (float height)
{
    return juce::Font (juce::FontOptions ("Arial", height, juce::Font::bold).withKerningFactor (0.055f));
}

juce::Image hardware (int index)
{
    auto sheet = juce::ImageCache::getFromMemory (BinaryData::hardware_png, BinaryData::hardware_pngSize);
    const auto side = sheet.getHeight();
    return sheet.getClippedImage ({ index * side, 0, side, side });
}

void drawPart (juce::Graphics& g, const juce::Image& image, juce::Point<float> centre, float radius)
{
    const auto shadow = centre.translated (radius * 0.11f, radius * 0.18f);
    juce::ColourGradient shade (juce::Colours::black, shadow, juce::Colours::transparentBlack,
                                shadow.translated (1.32f * radius, 0), true);
    shade.addColour (0.62, juce::Colours::black.withAlpha (0.80f));
    g.setGradientFill (shade);
    g.fillEllipse (juce::Rectangle<float> (2.7f * radius, 2.7f * radius).withCentre (shadow));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.setColour (juce::Colours::white);
    g.drawImage (image, juce::Rectangle<float> (2 * radius, 2 * radius).withCentre (centre));
}

void lamp (juce::Graphics& g, float x, bool lit)
{
    constexpr float y = 16.f;
    const juce::Point<float> centre { x, y };
    if (lit)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xeeff6200), centre,
                                                juce::Colours::transparentBlack, centre.translated (20, 0), true));
        g.fillEllipse (x - 20, y - 20, 40, 40);
    }
    g.setGradientFill (juce::ColourGradient (cream, x - 5, y - 6, recess, x + 4, y + 4, false));
    g.fillEllipse (x - 7, y - 7, 14, 14);
    g.setColour (juce::Colours::black);
    g.fillEllipse (x - 6, y - 6, 12, 12);
    g.setGradientFill (juce::ColourGradient (lit ? juce::Colours::lightyellow : juce::Colour (0xff985249),
                                            x - 1, y - 1, lit ? juce::Colour (0xffff4507) : juce::Colour (0xff340e15),
                                            x + 3, y + 2, true));
    g.fillEllipse (x - 5, y - 5, 10, 10);
    g.setColour (juce::Colours::white.withAlpha (0.75f));
    g.fillEllipse (x - 3, y - 3, 2.6f, 2.f);
}
}

ProFuzzLookAndFeel::ProFuzzLookAndFeel() : dial (hardware (0))
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffffcf84));
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xca190b19));
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::textColourId, cream);
    setColour (juce::PopupMenu::backgroundColourId, recess);
    setColour (juce::PopupMenu::textColourId, cream);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
    setColour (juce::PopupMenu::highlightedTextColourId, recess);
}

juce::Label* ProFuzzLookAndFeel::createSliderTextBox (juce::Slider& s)
{
    auto* box = LookAndFeel_V4::createSliderTextBox (s);
    box->setFont (juce::Font (juce::FontOptions ("Consolas", 15.f, juce::Font::bold)));
    box->setBorderSize (juce::BorderSize<int> (0));
    return box;
}

void ProFuzzLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                          float pos, float start, float end, juce::Slider& slider)
{
    const auto centre = juce::Rectangle<int> (x, y, w, h).toFloat().getCentre();
    const float outer = 0.5f * (float) juce::jmin (w, h);
    const float radius = outer * 0.79f;
    const auto angle = start + pos * (end - start);
    const int steps = outer > 50 ? 20 : 10;
    for (int i = 0; i <= steps; ++i)
    {
        const float a = start + (end - start) * (float) i / (float) steps;
        const bool major = (i % 5) == 0;
        g.setColour (a <= angle + 0.001f && slider.isEnabled() ? amber : cream.withAlpha (0.75f));
        g.drawLine ({ centre.getPointOnCircumference (outer * 0.84f, a),
                      centre.getPointOnCircumference (outer * (major ? 0.99f : 0.92f), a) }, major ? 2.6f : 1.6f);
    }
    drawPart (g, dial, centre, radius);
    // Keep the light source fixed as the indicator turns.
    const auto line = juce::Line<float> (centre.getPointOnCircumference (radius * 0.18f, angle),
                                         centre.getPointOnCircumference (radius * 0.65f, angle));
    g.setColour (recess);
    g.drawLine (line, juce::jmax (2.5f, radius * 0.09f));
    if (slider.isMouseOverOrDragging() || slider.hasKeyboardFocus (true))
    {
        g.setColour (amber);
        g.drawEllipse (juce::Rectangle<float> (radius * 1.42f, radius * 1.42f).withCentre (centre), 1.6f);
    }
}

FootSwitch::FootSwitch (bool isMk3)
    : Button (isMk3 ? "Mk III" : "Mk I / Mk II"), mk3 (isMk3), chrome (hardware (1))
{
    setClickingTogglesState (true);
}

void FootSwitch::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto choice = [&] (int x, const char* label, bool lit)
    {
        lamp (g, (float) x, lit);
        g.setFont (lettering (15.f));
        g.setColour (lit ? amber : cream.withAlpha (isEnabled() ? 0.9f : 0.55f));
        g.drawText (label, x + 11, 5, 49, 22, juce::Justification::centredLeft);
    };
    if (mk3)
        choice (54, "MK III", getToggleState());
    else
    {
        choice (23, "MK I", isEnabled() && ! getToggleState());
        choice (90, "MK II", isEnabled() && getToggleState());
    }
    const juce::Point<float> centre { 80.f, down ? 73.f : 70.f };
    drawPart (g, chrome, centre, down ? 35.f : 38.f);
    if (highlighted || hasKeyboardFocus (true))
    {
        g.setColour (amber);
        g.drawEllipse (juce::Rectangle<float> (76, 76).withCentre (centre), 1.5f);
    }
    if (mk3)
    {
        g.setColour (cream.withAlpha (0.75f));
        g.setFont (lettering (12.f));
        g.drawText ("v" JucePlugin_VersionString, 28, 114, 104, 18, juce::Justification::centred);
    }
}

ProFuzzAudioProcessorEditor::ProFuzzAudioProcessorEditor (ProFuzzAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    plate = juce::ImageCache::getFromMemory (BinaryData::plate_png, BinaryData::plate_pngSize);
    setLookAndFeel (&laf);

    setupKnob (level, "level", "MASTER", true);
    setupKnob (tone,  "tone",  "TONE",   true);
    setupKnob (drive, "drive", "FUZZ",   true);

    // Extras (small knobs).
    setupKnob (dying,  "dying",  "Dying",  false);
    setupKnob (crackle, "crackle", "Crackle", false);
    crackle.slider.setTooltip ("Enable Mk III and Breakup to add crackle");
    setupKnob (warmth, "warmth", "Warmth", false);
    setupKnob (bias,   "bias",   "Bias",   false);
    setupKnob (gate,   "gate",   "Gate",   false);
    setupKnob (mix,    "mix",    "Mix",    false);

    // Dying-flavor selector (combo box).
    dyModeBox.setName ("Dying mode");
    dyModeBox.addItemList ({ "Bias Drift", "Sputter", "Cap Leak" }, 1);
    dyModeBox.setColour (juce::ComboBox::backgroundColourId, recess);
    dyModeBox.setJustificationType (juce::Justification::centred);
    dyModeBox.setColour (juce::ComboBox::textColourId,       cream);
    dyModeBox.setColour (juce::ComboBox::outlineColourId,    amber.withAlpha (0.6f));
    dyModeBox.setColour (juce::ComboBox::arrowColourId,      amber);
    addAndMakeVisible (dyModeBox);
    dyModeAttach = std::make_unique<ComboAttachment> (processor.apvts, "dymode", dyModeBox);

    dyModeLabel.setText ("DYING MODE", juce::dontSendNotification);
    dyModeLabel.setJustificationType (juce::Justification::centred);
    dyModeLabel.setFont (lettering (14.f));
    dyModeLabel.setColour (juce::Label::textColourId, cream);
    addAndMakeVisible (dyModeLabel);

    // Mk I / Mk II voicing footswitch.
    addAndMakeVisible (footSw);
    footAttach = std::make_unique<ButtonAttachment> (processor.apvts, "voicing", footSw);
    setupKnob (breakup, "breakup", "Breakup", false);
    auto updateVoicing = [this]
    {
        const bool mk3 = mk3Button.getToggleState();
        footSw.setEnabled (! mk3);
        breakup.slider.setEnabled (mk3);
        breakup.slider.setAlpha (mk3 ? 1.f : 0.78f);
        breakup.label.setAlpha (mk3 ? 1.f : 0.5f);
        const bool active = mk3 && breakup.slider.getValue() > 0.0;
        crackle.slider.setEnabled (active);
        crackle.slider.setAlpha (active ? 1.f : 0.78f);
        crackle.label.setAlpha (active ? 1.f : 0.5f);
    };
    breakup.slider.onValueChange = updateVoicing;
    mk3Button.onStateChange = updateVoicing;
    addAndMakeVisible (mk3Button);
    mk3Attach = std::make_unique<ButtonAttachment> (processor.apvts, "mk3", mk3Button);
    updateVoicing();

    addAndMakeVisible (matchButton);
    setSize (600, 750);
    presets.setBounds (0, getHeight(), getWidth(), PresetBar::height);
    addAndMakeVisible (presets);
    setSize (getWidth(), getHeight() + PresetBar::height);
}

ProFuzzAudioProcessorEditor::~ProFuzzAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

void ProFuzzAudioProcessorEditor::setupKnob (Knob& k, const juce::String& paramID,
                                             const juce::String& text, bool big)
{
    k.slider.setName (text);
    addAndMakeVisible (k.slider);
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.20f, juce::MathConstants<float>::pi * 2.80f, true);
    k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 54, 18);

    k.label.setText (text.toUpperCase(), juce::dontSendNotification);
    k.label.setJustificationType (juce::Justification::centred);
    k.label.setFont (lettering (big ? 17.f : 13.f));
    addAndMakeVisible (k.label);

    k.attach = std::make_unique<SliderAttachment> (processor.apvts, paramID, k.slider);
}

//==============================================================================
void ProFuzzAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (plate, getLocalBounds().withTrimmedBottom (PresetBar::height).toFloat());

    g.setColour (cream);
    g.setFont (lettering (13.f));
    g.drawText ("OUT", 94, 87, 60, 20, juce::Justification::centred);
    g.drawText ("IN", 438, 87, 60, 20, juce::Justification::centred);
    g.setFont (lettering (15.f).withExtraKerningFactor (0.19f));
    g.drawText ("DONALDSON AUDIO", 184, 86, 232, 22, juce::Justification::centred);
    g.setColour (amber);
    for (int i = 0; i < 3; ++i)
    {
        g.fillRect (151, 93 + i * 4, 42, 2);
        g.fillRect (407, 93 + i * 4, 42, 2);
    }
    g.setColour (cream.withAlpha (0.60f));
    g.fillRect (208, 415, 28, 1);
}

void ProFuzzAudioProcessorEditor::resized()
{
    auto place = [] (Knob& k, int x, int y, int size)
    {
        k.label.setBounds (x - size / 2 - 4, y - size / 2 - 24, size + 8, 20);
        k.slider.setBounds (x - size / 2, y - size / 2, size, size + 19);
    };

    place (level, 138, 195, 112);
    place (tone,  300, 195, 112);
    place (drive, 462, 195, 112);

    Knob* extras[] = { &dying, &crackle, &warmth, &bias, &gate, &mix };
    for (int i = 0; i < 6; ++i)
        place (*extras[i], 90 + 84 * i, 337, 72);

    matchButton.setBounds (67, 399, 128, 35);
    dyModeLabel.setBounds (247, 401, 118, 32);
    dyModeBox.setBounds (376, 401, 155, 32);

    footSw.setBounds (58, 551, 160, 132);
    place (breakup, 300, 623, 80);
    mk3Button.setBounds (382, 551, 160, 132);
}
