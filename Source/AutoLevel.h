#pragma once
#include <JuceHeader.h>

// Compare the actual bypass signal with the final mix, before applying compensation.
class AutoLevel
{
public:
    static constexpr auto id = "match_level";
    static auto parameter()
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, "Auto Level", false);
    }

    static void restore (juce::AudioProcessorValueTreeState& params, juce::ValueTree state)
    {
        if (! state.getChildWithProperty ("id", id).isValid())
            state.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", 0.f } }), nullptr);
        params.replaceState (state);
    }

    void prepare (double sampleRate)
    {
        window = juce::jmax (1, juce::roundToInt (sampleRate * 0.1));
        gain.reset (sampleRate, 0.08);
        gain.setCurrentAndTargetValue (1.f);
        enabled = false;
    }

    void enable (bool on)
    {
        if (on == enabled) return;
        enabled = on;
        samples = 0;
        inSum = outSum = inputPower = outputPower = 0.;
        if (! on) gain.setTargetValue (1.f);
    }

    float next (float leftIn, float rightIn, float leftOut, float rightOut)
    {
        if (enabled)
        {
            inSum += (double) leftIn * leftIn + (double) rightIn * rightIn;
            outSum += (double) leftOut * leftOut + (double) rightOut * rightOut;
            if (++samples == window)
            {
                // Ignore rests, closed gates and effect tails. Fixed windows are independent of host block size.
                if (inSum > window * 3.e-7 && outSum > window * 1.e-9
                    && std::isfinite (inSum) && std::isfinite (outSum))
                {
                    inputPower = 0.85 * inputPower + inSum;
                    outputPower = 0.85 * outputPower + outSum;
                    gain.setTargetValue ((float) juce::jlimit (1. / 256., 8., std::sqrt (inputPower / outputPower)));
                }
                samples = 0;
                inSum = outSum = 0.;
            }
        }
        return gain.getNextValue();
    }

    void apply (const juce::AudioBuffer<float>& dry, juce::AudioBuffer<float>& out, float ceiling = 2.f)
    {
        if (! enabled && ! gain.isSmoothing()) return;
        const auto* l = dry.getReadPointer (0);
        const auto* r = dry.getNumChannels() > 1 ? dry.getReadPointer (1) : nullptr;
        auto* a = out.getWritePointer (0);
        auto* b = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            const float g = next (l[i], r ? r[i] : 0.f, a[i], b ? b[i] : 0.f);
            a[i] = juce::jlimit (-ceiling, ceiling, a[i] * g);
            if (b) b[i] = juce::jlimit (-ceiling, ceiling, b[i] * g);
        }
    }

private:
    bool enabled = false;
    int samples = 0, window = 1;
    double inSum = 0., outSum = 0., inputPower = 0., outputPower = 0.;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain { 1.f };
};

class AutoLevelButton final : public juce::ToggleButton
{
public:
    explicit AutoLevelButton (juce::AudioProcessorValueTreeState& params)
        : juce::ToggleButton ("Auto Level"), attachment (params, AutoLevel::id, *this)
    {
        setComponentID (AutoLevel::id);
        setTooltip ("Match the average output level to the original input for bypass comparisons.");
    }

    void paintButton (juce::Graphics& g, bool hover, bool down) override
    {
        const bool on = getToggleState();
        auto b = getLocalBounds().toFloat().reduced (1.f);
        const juce::Colour cream (0xffffe9bd), amber (0xffffb341), dark (0xff201b18);
        g.setGradientFill (juce::ColourGradient (cream, 0, 0, dark, 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 4.f);
        b.reduce (2.f, 2.f);
        g.setGradientFill (juce::ColourGradient (down ? dark : juce::Colour (0xff504941), 0, 0,
                                               juce::Colour (0xff161311), 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 3.f);
        const juce::Point<float> c { 15.f, b.getCentreY() };
        g.setColour (juce::Colours::black);
        g.fillEllipse (c.x - 6, c.y - 6, 12, 12);
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (amber, c, amber.withAlpha (0.f), c.translated (13, 0), true));
            g.fillEllipse (c.x - 13, c.y - 13, 26, 26);
        }
        g.setGradientFill (juce::ColourGradient (on ? cream : juce::Colour (0xff816052), c.translated (-1, -2),
                                                on ? amber : dark, c.translated (3, 3), true));
        g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9, 9);
        g.setColour (on ? amber : cream);
        g.setFont (juce::Font (juce::FontOptions ("Arial", 14.f, juce::Font::bold)));
        g.drawText ("AUTO LEVEL", b.withTrimmedLeft (20).withTrimmedRight (3), juce::Justification::centred);
        if (hover || hasKeyboardFocus (true))
        {
            g.setColour (amber);
            g.drawRoundedRectangle (b, 3.f, 1.5f);
        }
    }

private:
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};
