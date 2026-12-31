#pragma once
#include "PresetBar.h"

#include <JuceHeader.h>
#include "PluginProcessor.h"

//==============================================================================
class ProFuzzLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ProFuzzLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float pos, float startAngle, float endAngle,
                           juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
private:
    juce::Image dial;
};

//==============================================================================
class FootSwitch : public juce::Button
{
public:
    explicit FootSwitch (bool isMk3);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
private:
    const bool mk3;
    juce::Image chrome;
};

//==============================================================================
class ProFuzzAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ProFuzzAudioProcessorEditor (ProFuzzAudioProcessor&);
    ~ProFuzzAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ComboAttachment  = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    // One labelled rotary knob.
    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<SliderAttachment> attach;
    };

    void setupKnob (Knob& k, const juce::String& paramID, const juce::String& text,
                    bool big);

    ProFuzzAudioProcessor& processor;
    ProFuzzLookAndFeel laf;
    AutoLevelButton matchButton { processor.apvts };
    juce::Image plate;

    Knob drive, bias, tone, level, gate, mix, dying, warmth, crackle;

    // Dying-flavor selector.
    juce::ComboBox dyModeBox;
    juce::Label    dyModeLabel;
    std::unique_ptr<ComboAttachment> dyModeAttach;

    // Mk I / Mk II voicing footswitch + LED.
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    FootSwitch footSw { false };
    std::unique_ptr<ButtonAttachment> footAttach;
    FootSwitch mk3Button { true };
    std::unique_ptr<ButtonAttachment> mk3Attach;
    Knob breakup;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProFuzzAudioProcessorEditor)
    PresetBar presets { processor.apvts };
};
