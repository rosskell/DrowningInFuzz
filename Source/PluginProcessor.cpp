#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
namespace ParamID
{
    constexpr auto drive = "drive";   // Fuzz: sustain / gain
    constexpr auto tone  = "tone";    // Big Muff tone stack
    constexpr auto level = "level";   // Master volume
    constexpr auto bias   = "bias";    // clipping asymmetry (extra)
    constexpr auto dying  = "dying";   // failing-pedal amount (extra)
    constexpr auto dymode = "dymode";  // dying flavor (Bias Drift / Sputter / Cap Leak)
    constexpr auto warmth = "warmth";  // tube/valve warmth (extra)
    constexpr auto gate   = "gate";    // input noise gate (extra)
    constexpr auto mix    = "mix";     // dry/wet (extra)
    constexpr auto voicing= "voicing"; // Mk I (orig) vs Mk II (closer to real)
    constexpr auto mk3 = "mk3";
    constexpr auto breakup = "breakup";
    constexpr auto crackle = "crackle";
}

//==============================================================================
ProFuzzAudioProcessor::ProFuzzAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createParameterLayout())
{
}

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout
ProFuzzAudioProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    // Defaults match Drown.vstpreset. Saved sessions restore their own parameter values.

    // Fuzz: 0..100 -> input gain into the first clip stage. The Big Muff lives
    // deep in clipping, so even moderate settings are very saturated.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::drive, 1 }, "Fuzz",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 42.0f));

    // Tone: 0 (dark, full low path) .. 1 (bright, full high path).
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::tone, 1 }, "Tone",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.624f));

    // Master: output volume in dB.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::level, 1 }, "Master",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), -6.0f));

    // Bias: clipping asymmetry, -1..+1.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::bias, 1 }, "Bias",
        NormalisableRange<float> (-1.0f, 1.0f, 0.001f), -0.176f));

    // Dying: amount of failing-pedal character. 0 = healthy pedal.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::dying, 1 }, "Dying",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.544f));

    // Dying Mode: which failure flavor the Dying knob applies.
    //   Bias Drift = octave-ish grit + low bloat (the original loved sound)
    //   Sputter    = dying-battery sag/splutter (gain ducks under sustain)
    //   Cap Leak   = woolly, dull, blown-out lows + loss of treble definition
    params.push_back (std::make_unique<AudioParameterChoice>(
        ParameterID { ParamID::dymode, 1 }, "Dying Mode",
        StringArray { "Bias Drift", "Sputter", "Cap Leak" }, 2));

    // Warmth: tube/valve-style saturation blended over the fuzz. Rounds the
    // top end and adds even harmonics to soften the "digital" character.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::warmth, 1 }, "Warmth",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.832f));

    // Gate: threshold in dB. -100 = off.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::gate, 1 }, "Gate",
        NormalisableRange<float> (-100.0f, -20.0f, 0.1f), -100.0f));

    // Mix: 0 = dry, 1 = fully wet.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.412f));

    // Voicing footswitch: false = Mk I (the original bright voice you dialed in),
    // true = Mk II (re-tuned by spectral match to sound closer to the real pedal:
    // darker top, tighter lows, fuller mids). LED lit = Mk II.
    params.push_back (std::make_unique<AudioParameterBool>(
        ParameterID { ParamID::voicing, 1 }, "Voicing (Mk II)", false));
    params.push_back (std::make_unique<AudioParameterBool>(
        ParameterID { ParamID::mk3, 1 }, "Mk III", true));
    // Keep the switch's ID and 0/1 endpoints for old presets and automation.
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::breakup, 1 }, "Breakup", NormalisableRange<float> (0.f, 1.f, 0.01f), 0.57f,
        AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (100.f * v)) + "%"; })
            .withValueFromStringFunction ([] (const String& text) { return text.getFloatValue() / 100.f; })));
    params.push_back (std::make_unique<AudioParameterFloat>(
        ParameterID { ParamID::crackle, 1 }, "Crackle", NormalisableRange<float> (0.f, 100.f, 1.f), 54.f));

    params.push_back (AutoLevel::parameter());
    return { params.begin(), params.end() };
}

//==============================================================================
void ProFuzzAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    matcher.prepare (sampleRate);

    const auto numChannels = (juce::uint32) getTotalNumOutputChannels();

    // 8x oversampling (order 3) around the two clipping + tube stages. The extra
    // headroom keeps the added harmonics from aliasing back down as harsh
    // "digital" fizz -- part of the warmer, more analog character.
    constexpr int kOSFactor = 8;
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        numChannels, 3,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR);
    oversampling->initProcessing ((size_t) samplesPerBlock);

    // The clip stages + inter-stage LPFs run inside the oversampled domain.
    const double osRate = sampleRate * (double) kOSFactor;

    juce::dsp::ProcessSpec specBase;
    specBase.sampleRate       = sampleRate;
    specBase.maximumBlockSize = (juce::uint32) samplesPerBlock;
    specBase.numChannels      = 1;

    juce::dsp::ProcessSpec specOS = specBase;
    specOS.sampleRate       = osRate;
    specOS.maximumBlockSize = (juce::uint32) samplesPerBlock * kOSFactor;

    for (auto& f : inputHPF)
    {
        f.prepare (specBase);
        // Coupling-cap high-pass, dropped to 45 Hz: the reference pedal's failing
        // cap let far more low end through (+13 dB measured) than a healthy Muff.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 45.0f);
        f.reset();
    }

    for (auto& f : interLPF1)
    {
        f.prepare (specOS);
        // First inter-stage low-pass. Cutoff 18 kHz: re-tuned by spectral match
        // AFTER adding the DC-blocking coupling caps (which shifted stage 2's
        // operating point). The real pedal keeps real presence/bite up high;
        // earlier dark settings were compensating for a DC artifact. See match.py.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (osRate, 18000.0f);
        f.reset();
    }

    for (auto& f : interHPF1)
    {
        f.prepare (specOS);
        // Coupling cap after stage 1: blocks the DC that Bias injects, so the
        // asymmetry adds even harmonics to the SIGNAL instead of a static offset
        // (and stage 2 isn't starved by a standing DC level).
        // MUST be first-order: a 2nd-order biquad this far below the (oversampled)
        // sample rate puts its pole pair ~1e-4 from z=1 and goes unstable in
        // float32 -> motorboating. A one-pole HPF cannot oscillate.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass (osRate, 20.0f);
        f.reset();
    }

    for (auto& f : interLPF2)
    {
        f.prepare (specOS);
        // Second inter-stage low-pass, 15 kHz (matched). Together with LPF1 this
        // gives the broadband fuzz texture measured in Gtr_with_fuzz.wav.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (osRate, 15000.0f);
        f.reset();
    }

    for (auto& f : interHPF2)
    {
        f.prepare (specOS);
        // Coupling cap after stage 2: blocks DC before the output stage.
        // First-order for the same numerical-stability reason as interHPF1.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass (osRate, 20.0f);
        f.reset();
    }

    // Big Muff passive tone stack = a low-pass and a high-pass whose outputs are
    // crossfaded by the Tone knob. The dip where they cross = the mid scoop.
    for (auto& f : toneLPF)
    {
        f.prepare (specBase);
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 800.0f);
        f.reset();
    }
    for (auto& f : toneHPF)
    {
        f.prepare (specBase);
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (sampleRate, 2000.0f);
        f.reset();
    }

    for (auto& f : bloatShelf)
    {
        f.prepare (specBase);
        // Low shelf below 180 Hz; gain driven by the Dying knob in processBlock.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            sampleRate, 180.0f, 0.7f, 1.0f);
        f.reset();
    }

    for (auto& f : capLeakLPF)
    {
        f.prepare (specBase);
        // "Cap Leak" dying mode dulls the top; cutoff modulated in processBlock.
        // Default wide-open (no effect when that mode/amount is zero).
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (sampleRate, 20000.0f);
        f.reset();
    }

    for (auto& f : outputDC)
    {
        f.prepare (specBase);
        // Final safety DC blocker at the output. First-order so it can never
        // self-oscillate; catches any residual subsonic before it reaches the DAW.
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeFirstOrderHighPass (sampleRate, 12.0f);
        f.reset();
    }

    // Fixed corrections fitted to the first 120 seconds of the reamp.
    for (auto& bank : mk3Eq)
    {
        using Coeff = juce::dsp::IIR::Coefficients<float>;
        bank[0].coefficients = Coeff::makePeakFilter (sampleRate, 330.f, 0.41f, juce::Decibels::decibelsToGain (7.9f));
        bank[1].coefficients = Coeff::makePeakFilter (sampleRate, 430.f, 2.11f, juce::Decibels::decibelsToGain (-10.f));
        bank[2].coefficients = Coeff::makePeakFilter (sampleRate, 5050.f, 1.04f, juce::Decibels::decibelsToGain (12.f));
        bank[3].coefficients = Coeff::makePeakFilter (sampleRate, 11000.f, 0.85f, juce::Decibels::decibelsToGain (-11.4f));
        for (auto& filter : bank)
            filter.prepare (specBase);
    }
    // Extra drive sustains harmonics on note tails. Trim the resulting low rumble and fizz.
    for (auto& bank : breakupEq)
    {
        using Coeff = juce::dsp::IIR::Coefficients<float>;
        bank[0].coefficients = Coeff::makeHighPass (sampleRate, 63.f);
        bank[1].coefficients = Coeff::makePeakFilter (sampleRate, 4700.f, 2.f, juce::Decibels::decibelsToGain (-4.5f));
        bank[2].coefficients = Coeff::makeHighShelf (sampleRate, 6500.f, 0.72f, juce::Decibels::decibelsToGain (-14.f));
        for (auto& filter : bank)
            filter.prepare (specBase);
    }
    breakupBlend.reset (sampleRate, 0.02);
    breakupBlend.setCurrentAndTargetValue (0.f);
    crackleAmount.reset (sampleRate, 0.02);
    crackleAmount.setCurrentAndTargetValue (0.f);
    crackleFollow = 1.f - std::exp (-1.f / (0.003f * (float) sampleRate));
    // Compensate for the fraction of the random signal passed by the 2 kHz filter.
    jitterScale = std::sqrt (3.f * (float) sampleRate / 1100.f);
    for (auto& c : crackle)
    {
        using Coeff = juce::dsp::IIR::Coefficients<float>;
        c.edge.coefficients = Coeff::makeHighPass (sampleRate, 1800.f);
        c.jitter.coefficients = Coeff::makeLowPass (sampleRate, 2000.f);
        c.presence.coefficients = Coeff::makePeakFilter (sampleRate, 5750.f, 5.f, juce::Decibels::decibelsToGain (3.5f));
        c.shelf.coefficients = Coeff::makeHighShelf (sampleRate, 7400.f, 0.65f, juce::Decibels::decibelsToGain (-3.5f));
        for (auto* f : { &c.edge, &c.jitter, &c.presence, &c.shelf })
            f->prepare (specBase);
        c.envelope = 0.f;
        c.random.setSeed (1977); // Identical inputs stay centred, including offline renders.
    }
    mk3Blend.reset (sampleRate, 0.02);
    mk3Power.fill (0.f);
    mk3Blend.setCurrentAndTargetValue (apvts.getRawParameterValue (ParamID::mk3)->load());
    osRateHz    = osRate;
    lastVoicing = -1;
    applyVoicing ((int) apvts.getRawParameterValue (ParamID::voicing)->load());

    gateGain.fill (1.0f);
    sputterEnv.fill (0.0f);

    const double ramp = 0.02; // 20 ms smoothing
    driveGain.reset (sampleRate, ramp);
    biasAmt.reset   (sampleRate, ramp);
    outLevel.reset  (sampleRate, ramp);
    mixAmt.reset    (sampleRate, ramp);
    toneBlend.reset (sampleRate, ramp);
    dyingAmt.reset  (sampleRate, ramp);
    warmthAmt.reset (sampleRate, ramp);

    dryBuffer.setSize ((int) numChannels, samplesPerBlock);
}

void ProFuzzAudioProcessor::releaseResources()
{
    if (oversampling != nullptr)
        oversampling->reset();
}

//==============================================================================
void ProFuzzAudioProcessor::applyVoicing (int v)
{
    if (v == lastVoicing)
        return;
    lastVoicing = v;

    // Mk II values came from a spectral match of the DI rendered through the
    // chain against the real-pedal recording: the real pedal is much darker up
    // top and tighter in the lows than Mk I, with less mid scoop.
    const float inHz  = (v == 1) ?    75.0f :    45.0f; // input coupling HPF
    const float lp1Hz = (v == 1) ?  9500.0f : 18000.0f; // inter-stage LPF 1 (brighter Mk II)
    const float lp2Hz = (v == 1) ?  6500.0f : 15000.0f; // inter-stage LPF 2 (brighter Mk II)
    const float tLpHz = (v == 1) ?  1200.0f :   800.0f; // tone low path (more body)
    const float tHpHz = (v == 1) ?  1600.0f :  2000.0f; // tone high path (less scoop)

    for (auto& f : inputHPF)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, inHz);
    for (auto& f : interLPF1)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (osRateHz, lp1Hz);
    for (auto& f : interLPF2)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (osRateHz, lp2Hz);
    for (auto& f : toneLPF)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (currentSampleRate, tLpHz);
    for (auto& f : toneHPF)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeHighPass (currentSampleRate, tHpHz);
}

//==============================================================================
bool ProFuzzAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

//==============================================================================
void ProFuzzAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh      = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    // --- Read & smooth parameters ---
    const float driveDb = juce::jmap (apvts.getRawParameterValue (ParamID::drive)->load(),
                                      0.0f, 100.0f, 0.0f, 40.0f);
    const bool mk3 = apvts.getRawParameterValue (ParamID::mk3)->load() > 0.5f;
    mk3Blend.setTargetValue (mk3 ? 1.f : 0.f);
    const float breakup = mk3 ? apvts.getRawParameterValue (ParamID::breakup)->load() : 0.f;
    breakupBlend.setTargetValue (breakup);
    crackleAmount.setTargetValue (breakup * (apvts.getRawParameterValue (ParamID::crackle)->load() * 0.01f));
    const bool useCrackle = crackleAmount.isSmoothing() || crackleAmount.getTargetValue() > 0.f;
    driveGain.setTargetValue (juce::Decibels::decibelsToGain (mk3 ? driveDb + (9.f + 23.f * breakup) : driveDb));
    outLevel.setTargetValue (juce::Decibels::decibelsToGain (
        apvts.getRawParameterValue (ParamID::level)->load()));
    mixAmt.setTargetValue (apvts.getRawParameterValue (ParamID::mix)->load());
    const float tone = apvts.getRawParameterValue (ParamID::tone)->load();
    toneBlend.setTargetValue (mk3 ? tone * 0.68f / 0.9f : tone);

    const float dying = apvts.getRawParameterValue (ParamID::dying)->load();
    dyingAmt.setTargetValue (dying);
    warmthAmt.setTargetValue (apvts.getRawParameterValue (ParamID::warmth)->load());

    // Voicing footswitch: refresh filter cutoffs only when it changes.
    applyVoicing (mk3 ? 1 : (int) apvts.getRawParameterValue (ParamID::voicing)->load());

    const float baseBias = apvts.getRawParameterValue (ParamID::bias)->load();
    const int   dyMode   = (int) apvts.getRawParameterValue (ParamID::dymode)->load();

    // Each dying flavor maps the Dying knob to a different mix of: extra bias
    // (grit), low-shelf bloat, top-end dulling (Cap Leak), and sag (Sputter).
    float biasExtra = 0.0f, bloatDb = 0.0f, capLeakHz = 20000.0f;
    float sputterDepth = 0.0f;
    switch (dyMode)
    {
        case 1: // Sputter — dying-battery sag/splutter
            biasExtra    = -dying * 0.12f;
            bloatDb      =  dying * 4.0f;
            sputterDepth =  dying;
            break;
        case 2: // Cap Leak — woolly, dull, blown lows + lost treble
            bloatDb   = dying * 12.0f;
            capLeakHz = juce::jmap (dying, 0.0f, 1.0f, 20000.0f, 1800.0f);
            break;
        default: // 0 = Bias Drift — octave grit + bloat (the original sound)
            biasExtra = -dying * 0.25f;
            bloatDb   =  dying * 9.0f;
            break;
    }
    biasAmt.setTargetValue ((baseBias + biasExtra) * 0.5f);

    for (auto& f : bloatShelf)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            currentSampleRate, 180.0f, 0.7f, juce::Decibels::decibelsToGain (bloatDb));

    for (auto& f : capLeakLPF)
        f.coefficients = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            currentSampleRate, capLeakHz);

    const float gateThrDb = apvts.getRawParameterValue (ParamID::gate)->load();
    const float gateThr   = juce::Decibels::decibelsToGain (gateThrDb);

    // --- Stash dry signal for the mix control ---
    dryBuffer.makeCopyOf (buffer, true);

    // --- Input noise gate (per channel, smoothed gain) ---
    const float gateRelease = 0.9995f; // close slowly to avoid chatter
    for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
    {
        auto* x = buffer.getWritePointer (ch);
        float g = gateGain[(size_t) ch];

        for (int n = 0; n < numSamples; ++n)
        {
            const float target = (std::abs (x[n]) > gateThr) ? 1.0f : 0.0f;
            g = (target > g) ? target                       // open fast
                             : g * gateRelease + target * (1.0f - gateRelease);
            x[n] *= g;
        }
        gateGain[(size_t) ch] = g;
    }

    // --- Input coupling high-pass + drive ---
    for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
    {
        auto* x = buffer.getWritePointer (ch);
        auto& hp = inputHPF[(size_t) ch];
        auto dg = driveGain;   // per-channel copy so each channel sees the same ramp
        for (int n = 0; n < numSamples; ++n)
            x[n] = hp.processSample (x[n]) * dg.getNextValue();

        if (useCrackle)
        {
            auto& c = crackle[(size_t) ch];
            auto amount = crackleAmount;
            for (int n = 0; n < numSamples; ++n)
            {
                const float s = x[n];
                c.envelope += crackleFollow * (std::abs (s) - c.envelope);
                // Ease off as the note decays into pickup noise.
                const float a = amount.getNextValue() * juce::jmin (1.f, 1.7f * c.envelope);
                // Cubing favours brief bias excursions. The guitar envelope gates them.
                const float j = c.jitter.processSample (c.random.nextFloat() - 0.5f) * jitterScale;
                const float drift = 0.4f * c.envelope + 0.066f * a * j * j * j * juce::jmin (c.envelope, 7.f);
                x[n] = (1.f + 2.f * a) * (s + a * (1.6f * c.edge.processSample (s) + drift));
            }
        }
    }
    // Advance the master smoother once for the block. Without this, the member
    // never moves: each block restarts the ramp from a stuck value, producing a
    // block-rate sawtooth on the parameter = motorboating while knobs change.
    driveGain.skip (numSamples);

    // --- Oversampled two-stage clipping with inter-stage filtering ---
    juce::dsp::AudioBlock<float> block (buffer);
    auto osBlock = oversampling->processSamplesUp (block);

    const int osSamples = (int) osBlock.getNumSamples();
    for (int ch = 0; ch < (int) osBlock.getNumChannels() && ch < kNumCh; ++ch)
    {
        auto* d  = osBlock.getChannelPointer ((size_t) ch);
        auto& l1 = interLPF1[(size_t) ch];
        auto& h1 = interHPF1[(size_t) ch];
        auto& l2 = interLPF2[(size_t) ch];
        auto& h2 = interHPF2[(size_t) ch];
        auto  bv = biasAmt;
        auto  wv = warmthAmt;

        for (int n = 0; n < osSamples; ++n)
        {
            const float b = bv.getNextValue();
            const float w = wv.getNextValue();
            float s = d[n];
            s = clipStage (s, b);     // stage 1
            s = l1.processSample (s); // inter-stage LPF 1
            s = h1.processSample (s); // coupling cap 1 (DC block)
            s = clipStage (s, b);     // stage 2
            s = l2.processSample (s); // inter-stage LPF 2
            s = h2.processSample (s); // coupling cap 2 (DC block)
            s = tubeStage (s, w);     // valve warmth (DC-safe, soft top)
            d[n] = s;
        }
    }
    biasAmt.skip   (osSamples);   // advance master smoothers (see driveGain note)
    warmthAmt.skip (osSamples);

    oversampling->processSamplesDown (block);

    // --- Big Muff tone stack: crossfade low-path vs high-path ---
    for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
    {
        auto* x = buffer.getWritePointer (ch);
        auto& lp = toneLPF[(size_t) ch];
        auto& hp = toneHPF[(size_t) ch];
        auto& bs = bloatShelf[(size_t) ch];
        auto tb = toneBlend;
        for (int n = 0; n < numSamples; ++n)
        {
            const float t    = tb.getNextValue();
            const float low  = lp.processSample (x[n]);
            const float high = hp.processSample (x[n]);
            // Tone-stack crossfade, then failing-cap low bloat (Dying knob).
            x[n] = bs.processSample (low * (1.0f - t) + high * t);
        }
    }
    toneBlend.skip (numSamples);   // advance master smoother (see driveGain note)

    // --- Dying-mode post FX (Cap Leak dulling + Sputter sag) ---
    // Both are multiplicative / low-pass only, so silence stays silent (the
    // motorboating lesson): no source can inject energy with no input.
    if (dyMode == 2 && capLeakHz < 19000.0f)
    {
        for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
        {
            auto* x = buffer.getWritePointer (ch);
            auto& lp = capLeakLPF[(size_t) ch];
            for (int n = 0; n < numSamples; ++n)
                x[n] = lp.processSample (x[n]);
        }
    }
    if (dyMode == 1 && sputterDepth > 0.0f)
    {
        // Dying-battery sag: a slow envelope ducks the gain under sustain, so
        // notes bloom then choke and splutter. env -> 0 on silence => gain -> 1.
        const float atk = 1.0f - std::exp (-1.0f / (0.005f * (float) currentSampleRate));
        const float rel = 1.0f - std::exp (-1.0f / (0.180f * (float) currentSampleRate));
        for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
        {
            auto* x = buffer.getWritePointer (ch);
            float env = sputterEnv[(size_t) ch];
            for (int n = 0; n < numSamples; ++n)
            {
                const float a = std::abs (x[n]);
                env += (a > env ? atk : rel) * (a - env);
                const float sag = sputterDepth * env * 6.0f;
                x[n] *= 1.0f / (1.0f + sag);
            }
            sputterEnv[(size_t) ch] = env;
        }
    }

    if (mk3 || mk3Blend.isSmoothing())
    {
        const float trim = juce::Decibels::decibelsToGain (-12.5f);
        const float follow = 1.f / (0.04f * (float) currentSampleRate);
        for (int ch = 0; ch < numCh; ++ch)
        {
            auto* wet = buffer.getWritePointer (ch);
            auto blend = mk3Blend;
            auto grit = breakupBlend;
            auto amount = crackleAmount;
            auto& c = crackle[(size_t) ch];
            auto& filters = breakupEq[(size_t) ch];
            auto& bank = mk3Eq[(size_t) ch];
            auto& power = mk3Power[(size_t) ch];
            for (int n = 0; n < numSamples; ++n)
            {
                float s = wet[n];
                for (auto& filter : bank)
                    s = filter.processSample (s);
                s *= trim;
                // 40 ms power follower before Master, with bounded gain on quiet tails.
                power += follow * (s * s - power);
                s *= 1.07f * std::pow (0.006f / (0.0006f + power), 0.14f);
                if (breakup > 0.f || grit.isSmoothing())
                {
                    float shaped = s;
                    for (auto& filter : filters)
                        shaped = filter.processSample (shaped);
                    if (useCrackle)
                        shaped += amount.getNextValue() * (c.shelf.processSample (c.presence.processSample (shaped)) - shaped);
                    s += grit.getNextValue() * (0.86f * shaped - s);
                }
                wet[n] += blend.getNextValue() * (s - wet[n]);
            }
            if (breakup == 0.f && breakupBlend.isSmoothing() && ! grit.isSmoothing())
                for (auto& filter : filters)
                    filter.reset();
            if (! mk3 && ! blend.isSmoothing())
            {
                power = 0.f;
                for (auto& filter : bank)
                    filter.reset();
            }
        }
        mk3Blend.skip (numSamples);
        breakupBlend.skip (numSamples);
    }
    if (crackleAmount.isSmoothing() && crackleAmount.skip (numSamples) == 0.f)
    {
        for (auto& c : crackle)
        {
            c.envelope = 0.f;
            for (auto* f : { &c.edge, &c.jitter, &c.presence, &c.shelf })
                f->reset();
        }
    }

    // --- Master volume + dry/wet mix ---
    for (int ch = 0; ch < numCh; ++ch)
    {
        auto* wet = buffer.getWritePointer (ch);
        const auto* dry = dryBuffer.getReadPointer (juce::jmin (ch, dryBuffer.getNumChannels() - 1));
        auto ol = outLevel;
        auto mx = mixAmt;
        for (int n = 0; n < numSamples; ++n)
        {
            const float m = mx.getNextValue();
            wet[n] = (wet[n] * ol.getNextValue() * m) + (dry[n] * (1.0f - m));
        }
    }
    outLevel.skip (numSamples);   // advance master smoothers (see driveGain note)
    mixAmt.skip   (numSamples);

    // --- Final safety: DC block + clamp (defends against any subsonic build-up
    //     or NaN/inf leaking to the DAW) ---
    for (int ch = 0; ch < numCh && ch < kNumCh; ++ch)
    {
        auto* x  = buffer.getWritePointer (ch);
        auto& dc = outputDC[(size_t) ch];
        for (int n = 0; n < numSamples; ++n)
        {
            float s = dc.processSample (x[n]);
            if (! std::isfinite (s)) s = 0.0f;
            x[n] = juce::jlimit (-2.0f, 2.0f, s);
        }
    }
    matcher.enable (apvts.getRawParameterValue (AutoLevel::id)->load() >= 0.5f);
    matcher.apply (dryBuffer, buffer);
}

//==============================================================================
juce::AudioProcessorEditor* ProFuzzAudioProcessor::createEditor()
{
    return new ProFuzzAudioProcessorEditor (*this);
}

//==============================================================================
void ProFuzzAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto state = apvts.copyState(); auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void ProFuzzAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            for (auto id : { ParamID::mk3, ParamID::breakup, ParamID::crackle })
                if (! state.getChildWithProperty ("id", id).isValid())
                    state.appendChild (juce::ValueTree ("PARAM", { { "id", id }, { "value", 0.f } }), nullptr);
            AutoLevel::restore (apvts, state);
        }
}

//==============================================================================
// This creates new instances of the plugin.
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ProFuzzAudioProcessor();
}
