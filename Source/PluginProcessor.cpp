#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;

    juce::ParameterID pid (const char* id) { return { id, 1 }; }

    juce::AudioParameterFloatAttributes fmt (std::function<juce::String (float)> f)
    {
        return juce::AudioParameterFloatAttributes().withStringFromValueFunction (
            [f] (float v, int) { return f (v); });
    }

    auto dB  = [] (float v) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + " %"; };
    auto hz  = [] (float v) { return juce::String (juce::roundToInt (v)) + " Hz"; };
    auto ms  = [] (float v) { return juce::String (juce::roundToInt (v)) + " ms"; };

    // ---- Reglages selon la source (0 = Voix+Guitare, 1 = Voix, 2 = Guitare)
    struct SourceVoicing { float lowF, midF, midQ, highF, deessF; };
    const SourceVoicing voicings[] = {
        { 110.0f, 2000.0f, 0.8f,  9000.0f, 6000.0f },   // Voix + Guitare
        { 120.0f, 3000.0f, 0.9f, 10000.0f, 6500.0f },   // Voix seule : presence
        { 100.0f,  400.0f, 1.0f,  8000.0f, 4500.0f },   // Guitare seule : zone "boite"
    };

    // ---- Modes du compresseur
    struct CompMode { float ratio, attackMs, releaseMs, maxDepthDb; };
    const CompMode compModes[] = {
        { 2.0f, 20.0f, 200.0f, 24.0f },   // Doux
        { 4.0f,  5.0f, 100.0f, 30.0f },   // Voix pop
        { 4.0f, 30.0f,  80.0f, 24.0f },   // Punch guitare
        { 6.0f,  2.0f, 250.0f, 30.0f },   // Lisse live
    };

    // ---- Modes de reverb
    struct RevMode { float room, damp, width, preMs, hpHz, lpHz, gain; };
    const RevMode revModes[] = {
        { 0.35f, 0.50f, 0.60f,  5.0f, 150.0f,  9000.0f, 1.0f },   // Chambre
        { 0.72f, 0.40f, 0.90f, 20.0f, 200.0f,  8000.0f, 0.9f },   // Salle
        { 0.60f, 0.15f, 1.00f, 10.0f, 300.0f, 12000.0f, 0.9f },   // Plate
        { 0.93f, 0.35f, 1.00f, 40.0f, 200.0f,  6500.0f, 0.8f },   // Eglise
        { 0.50f, 0.10f, 0.50f,  0.0f, 500.0f,  4000.0f, 1.2f },   // Spring
    };

    // ---- Presets usine
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> list = {
            { "Acoustique", {} },   // = valeurs par defaut
            { "Voix folk", { {"source",1}, {"gateThresh",-55}, {"hpfFreq",100}, {"eqLow",-1}, {"eqMid",2}, {"eqHigh",2.5f},
                             {"deessAmt",50}, {"compMode",1}, {"compAmt",55}, {"warmAmt",20},
                             {"delayOn",1}, {"delayMix",12}, {"delayTime",320}, {"delayFb",25},
                             {"revMode",2}, {"revMix",22} } },
            { "Guitare acoustique", { {"source",2}, {"gateThresh",-65}, {"hpfFreq",70}, {"eqLow",-1.5f}, {"eqMid",-2}, {"eqHigh",2},
                             {"deessOn",0}, {"compMode",2}, {"compAmt",40}, {"warmAmt",20},
                             {"revMode",0}, {"revMix",20} } },
            { "Studio propre", { {"gateThresh",-65}, {"hpfFreq",80}, {"eqMid",0}, {"eqHigh",0}, {"deessAmt",30},
                             {"compAmt",30}, {"warmOn",0}, {"revMode",0}, {"revMix",12} } },
            { "Ballade live", { {"compMode",3}, {"compAmt",50}, {"delayOn",1}, {"delayMix",15}, {"delayTime",420},
                             {"delayFb",30}, {"revMode",1}, {"revMix",30} } },
            { "Grande eglise", { {"compMode",3}, {"compAmt",45}, {"warmAmt",15}, {"revMode",3}, {"revMix",35}, {"revTone",40} } },
        };
        return list;
    }
}

//==============================================================================
juce::StringArray BraiseProcessor::sourceNames()     { return { "Voix + Guitare", "Voix seule", "Guitare seule" }; }
juce::StringArray BraiseProcessor::compModeNames()   { return { "Doux", "Voix pop", "Punch guitare", "Lisse live" }; }
juce::StringArray BraiseProcessor::reverbModeNames() { return { "Chambre", "Salle", "Plate", "Eglise", "Spring" }; }

juce::AudioProcessorValueTreeState::ParameterLayout BraiseProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> ps;
    auto range = [] (float lo, float hi, float step = 0.01f, float skew = 1.0f)
    { return juce::NormalisableRange<float> (lo, hi, step, skew); };

    ps.push_back (std::make_unique<APC> (pid ("source"), "Source", sourceNames(), 0));
    ps.push_back (std::make_unique<APF> (pid ("inGain"), "Entree", range (-24, 24, 0.1f), 0.0f, fmt (dB)));

    ps.push_back (std::make_unique<APB> (pid ("gateOn"), "Gate On", true));
    ps.push_back (std::make_unique<APF> (pid ("gateThresh"), "Gate Seuil", range (-80, -20, 0.1f), -60.0f, fmt (dB)));

    ps.push_back (std::make_unique<APB> (pid ("hpfOn"), "Coupe-bas On", true));
    ps.push_back (std::make_unique<APF> (pid ("hpfFreq"), "Coupe-bas Freq", range (20, 300, 1, 0.5f), 90.0f, fmt (hz)));

    ps.push_back (std::make_unique<APB> (pid ("eqOn"), "EQ On", true));
    ps.push_back (std::make_unique<APF> (pid ("eqLow"),  "EQ Graves",  range (-12, 12, 0.1f), 0.0f, fmt (dB)));
    ps.push_back (std::make_unique<APF> (pid ("eqMid"),  "EQ Mediums", range (-12, 12, 0.1f), 1.5f, fmt (dB)));
    ps.push_back (std::make_unique<APF> (pid ("eqHigh"), "EQ Aigus",   range (-12, 12, 0.1f), 2.0f, fmt (dB)));

    ps.push_back (std::make_unique<APB> (pid ("deessOn"), "De-esser On", true));
    ps.push_back (std::make_unique<APF> (pid ("deessAmt"), "De-esser Dose", range (0, 100, 1), 40.0f, fmt (pct)));

    ps.push_back (std::make_unique<APB> (pid ("compOn"), "Comp On", true));
    ps.push_back (std::make_unique<APC> (pid ("compMode"), "Comp Mode", compModeNames(), 0));
    ps.push_back (std::make_unique<APF> (pid ("compAmt"), "Comp Dose", range (0, 100, 1), 45.0f, fmt (pct)));
    ps.push_back (std::make_unique<APF> (pid ("compMix"), "Comp Mix", range (0, 100, 1), 100.0f, fmt (pct)));

    ps.push_back (std::make_unique<APB> (pid ("warmOn"), "Chaleur On", true));
    ps.push_back (std::make_unique<APF> (pid ("warmAmt"), "Chaleur Dose", range (0, 100, 1), 25.0f, fmt (pct)));

    ps.push_back (std::make_unique<APB> (pid ("delayOn"), "Delay On", false));
    ps.push_back (std::make_unique<APF> (pid ("delayMix"), "Delay Dose", range (0, 100, 1), 15.0f, fmt (pct)));
    ps.push_back (std::make_unique<APF> (pid ("delayTime"), "Delay Temps", range (60, 1000, 1, 0.6f), 350.0f, fmt (ms)));
    ps.push_back (std::make_unique<APF> (pid ("delayFb"), "Delay Retour", range (0, 80, 1), 25.0f, fmt (pct)));

    ps.push_back (std::make_unique<APB> (pid ("revOn"), "Reverb On", true));
    ps.push_back (std::make_unique<APC> (pid ("revMode"), "Reverb Mode", reverbModeNames(), 1));
    ps.push_back (std::make_unique<APF> (pid ("revMix"), "Reverb Dose", range (0, 100, 1), 25.0f, fmt (pct)));
    ps.push_back (std::make_unique<APF> (pid ("revSize"), "Reverb Taille", range (0, 100, 1), 50.0f, fmt (pct)));
    ps.push_back (std::make_unique<APF> (pid ("revTone"), "Reverb Tonalite", range (0, 100, 1), 50.0f, fmt (pct)));

    ps.push_back (std::make_unique<APF> (pid ("outGain"), "Sortie", range (-24, 12, 0.1f), 0.0f, fmt (dB)));
    ps.push_back (std::make_unique<APB> (pid ("limitOn"), "Limiteur On", true));

    return { ps.begin(), ps.end() };
}

//==============================================================================
BraiseProcessor::BraiseProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Entree", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Sortie", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Braise", createLayout())
{
}

bool BraiseProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void BraiseProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr    = sampleRate;
    numCh = juce::jmax (1, getTotalNumOutputChannels());

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numCh };

    gate.prepare (spec);
    gate.setRatio (10.0f);
    gate.setAttack (1.0f);
    gate.setRelease (120.0f);

    hpf.prepare (spec);
    hpf.setType (juce::dsp::StateVariableTPTFilterType::highpass);

    eqLow.prepare (spec);  eqMid.prepare (spec);  eqHigh.prepare (spec);
    for (auto& v : lastEq) v = -1000.0f;
    updateEq ((int) p ("source"), p ("eqLow"), p ("eqMid"), p ("eqHigh"));

    deessSplit.prepare (spec);
    deessSplit.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
    deessEnv = 0.0f;
    lastDeessSource = -1;

    comp.prepare (spec);

    dryBuffer.setSize (numCh, samplesPerBlock);
    wetBuffer.setSize (numCh, samplesPerBlock);

    echo.prepare (spec);
    echo.setMaximumDelayInSamples ((int) (sampleRate * 1.1));
    echoTimeSmoothed.reset (sampleRate, 0.25);
    echoTimeSmoothed.setCurrentAndTargetValue (p ("delayTime"));
    echoLp[0] = echoLp[1] = 0.0f;

    preDelay.prepare (spec);
    preDelay.setMaximumDelayInSamples ((int) (sampleRate * 0.1));
    reverb.prepare (spec);
    revHp.prepare (spec);  revHp.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    revLp.prepare (spec);  revLp.setType (juce::dsp::StateVariableTPTFilterType::lowpass);

    limiter.prepare (spec);
    limiter.setThreshold (-0.5f);
    limiter.setRelease (80.0f);

    inGainSm.reset (sampleRate, 0.05);
    outGainSm.reset (sampleRate, 0.05);
    inGainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("inGain")));
    outGainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
}

void BraiseProcessor::updateEq (int source, float low, float mid, float high)
{
    if (lastEq[0] == (float) source && lastEq[1] == low && lastEq[2] == mid && lastEq[3] == high)
        return;

    lastEq[0] = (float) source;  lastEq[1] = low;  lastEq[2] = mid;  lastEq[3] = high;
    const auto& v = voicings[juce::jlimit (0, 2, source)];
    using C = juce::dsp::IIR::Coefficients<float>;
    *eqLow.state  = *C::makeLowShelf  (sr, v.lowF,  0.707f, juce::Decibels::decibelsToGain (low));
    *eqMid.state  = *C::makePeakFilter (sr, v.midF, v.midQ, juce::Decibels::decibelsToGain (mid));
    *eqHigh.state = *C::makeHighShelf (sr, juce::jmin (v.highF, (float) sr * 0.45f), 0.707f,
                                       juce::Decibels::decibelsToGain (high));
}

//==============================================================================
void BraiseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int n  = buffer.getNumSamples();
    const int ch = juce::jmin (buffer.getNumChannels(), numCh);
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, n);
    if (n == 0 || ch == 0) return;

    if (dryBuffer.getNumSamples() < n)
    {
        dryBuffer.setSize (numCh, n, false, false, true);
        wetBuffer.setSize (numCh, n, false, false, true);
    }

    autoCalibrationStep (buffer, ch, n);   // mesure sur le signal brut, avant tout reglage

    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) ch, (size_t) n);
    juce::dsp::ProcessContextReplacing<float> ctx (block);
    const int source = (int) p ("source");

    // 1) Entree
    inGainSm.setTargetValue (juce::Decibels::decibelsToGain (p ("inGain")));
    for (int i = 0; i < n; ++i)
    {
        const float g = inGainSm.getNextValue();
        for (int c = 0; c < ch; ++c) buffer.getWritePointer (c)[i] *= g;
    }
    {
        float pk = 0.0f;
        for (int c = 0; c < ch; ++c) pk = juce::jmax (pk, buffer.getMagnitude (c, 0, n));
        inputPeak.store (juce::jmax (pk, inputPeak.load()));
    }

    // 2) Gate
    if (on ("gateOn"))
    {
        gate.setThreshold (p ("gateThresh"));
        gate.process (ctx);
    }

    // 3) Coupe-bas
    if (on ("hpfOn"))
    {
        hpf.setCutoffFrequency (p ("hpfFreq"));
        hpf.process (ctx);
    }

    // 4) EQ 3 bandes (frequences adaptees a la source)
    if (on ("eqOn"))
    {
        updateEq (source, p ("eqLow"), p ("eqMid"), p ("eqHigh"));
        eqLow.process (ctx);  eqMid.process (ctx);  eqHigh.process (ctx);
    }

    // 5) De-esser : on compresse seulement la bande aigue
    if (on ("deessOn"))
    {
        if (source != lastDeessSource)
        {
            deessSplit.setCutoffFrequency (juce::jmin (voicings[juce::jlimit (0, 2, source)].deessF, (float) sr * 0.4f));
            lastDeessSource = source;
        }
        const float amt    = p ("deessAmt") / 100.0f;
        const float thresh = juce::Decibels::decibelsToGain (-18.0f - 27.0f * amt);
        const float ratio  = 1.0f + 7.0f * amt;
        const float att    = std::exp (-1.0f / (0.0005f * (float) sr));
        const float rel    = std::exp (-1.0f / (0.060f  * (float) sr));

        float lo[2], hi[2];
        for (int i = 0; i < n; ++i)
        {
            float lvl = 0.0f;
            for (int c = 0; c < ch; ++c)
            {
                deessSplit.processSample (c, buffer.getReadPointer (c)[i], lo[c], hi[c]);
                lvl = juce::jmax (lvl, std::abs (hi[c]));
            }
            deessEnv = lvl > deessEnv ? att * deessEnv + (1 - att) * lvl
                                      : rel * deessEnv + (1 - rel) * lvl;
            float g = 1.0f;
            if (deessEnv > thresh)
                g = std::pow (deessEnv / thresh, 1.0f / ratio - 1.0f);
            for (int c = 0; c < ch; ++c)
                buffer.getWritePointer (c)[i] = lo[c] + hi[c] * g;
        }
    }

    // 6) Compresseur (modes + mix parallele + gain auto)
    if (on ("compOn"))
    {
        const auto& m   = compModes[juce::jlimit (0, 3, (int) p ("compMode"))];
        const float thr = -m.maxDepthDb * p ("compAmt") / 100.0f;
        const float makeup = juce::Decibels::decibelsToGain (-thr * (1.0f - 1.0f / m.ratio) * 0.6f);
        const float mix = p ("compMix") / 100.0f;

        comp.setThreshold (thr);
        comp.setRatio (m.ratio);
        comp.setAttack (m.attackMs);
        comp.setRelease (m.releaseMs);

        float before = 0.0f;
        for (int c = 0; c < ch; ++c)
        {
            dryBuffer.copyFrom (c, 0, buffer, c, 0, n);
            before += buffer.getRMSLevel (c, 0, n);
        }
        comp.process (ctx);
        float after = 0.0f;
        for (int c = 0; c < ch; ++c) after += buffer.getRMSLevel (c, 0, n);

        if (before > 1.0e-5f)
        {
            const float grNow = juce::jmin (0.0f, juce::Decibels::gainToDecibels (after / before));
            compGainReductionDb.store (grNow);
        }

        for (int c = 0; c < ch; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            auto* s = dryBuffer.getReadPointer (c);
            for (int i = 0; i < n; ++i)
                d[i] = (d[i] * makeup) * mix + s[i] * (1.0f - mix);
        }
    }
    else
        compGainReductionDb.store (0.0f);

    // 7) Chaleur (saturation douce type lampe)
    if (on ("warmOn"))
    {
        const float amt   = p ("warmAmt") / 100.0f;
        const float drive = 1.0f + 5.0f * amt;
        const float norm  = 1.0f / std::tanh (drive);
        const float wet   = 0.3f + 0.7f * amt;
        for (int c = 0; c < ch; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                const float x   = d[i];
                const float sat = std::tanh (drive * x + 0.08f * amt * x * x) * norm * 0.9f;
                d[i] = x + (sat - x) * wet * amt;
            }
        }
    }

    // 8) Delay (echo filtre)
    if (on ("delayOn"))
    {
        const float mix = p ("delayMix") / 100.0f;
        const float fb  = p ("delayFb") / 100.0f;
        echoTimeSmoothed.setTargetValue (p ("delayTime"));
        const float lpCoef = std::exp (-2.0f * juce::MathConstants<float>::pi * 3500.0f / (float) sr);

        for (int i = 0; i < n; ++i)
        {
            const float dSamples = echoTimeSmoothed.getNextValue() * 0.001f * (float) sr;
            for (int c = 0; c < ch; ++c)
            {
                auto* d = buffer.getWritePointer (c);
                const float delayed = echo.popSample (c, dSamples);
                echoLp[c] = (1.0f - lpCoef) * delayed + lpCoef * echoLp[c];
                echo.pushSample (c, d[i] + echoLp[c] * fb);
                d[i] += echoLp[c] * mix;
            }
        }
    }

    // 9) Reverb (modes + taille + tonalite)
    if (on ("revOn"))
    {
        const auto& m   = revModes[juce::jlimit (0, 4, (int) p ("revMode"))];
        const float mix = p ("revMix") / 100.0f;
        const float sizeAdj = (p ("revSize") - 50.0f) / 50.0f;   // -1..+1
        const float toneAdj = (p ("revTone") - 50.0f) / 50.0f;   // -1..+1

        juce::Reverb::Parameters rp;
        rp.roomSize   = juce::jlimit (0.05f, 0.98f, m.room + sizeAdj * 0.25f);
        rp.damping    = juce::jlimit (0.0f, 1.0f, m.damp - toneAdj * 0.25f);
        rp.width      = m.width;
        rp.wetLevel   = 1.0f;
        rp.dryLevel   = 0.0f;
        rp.freezeMode = 0.0f;
        reverb.setParameters (rp);

        revHp.setCutoffFrequency (m.hpHz);
        revLp.setCutoffFrequency (juce::jlimit (1500.0f, (float) sr * 0.45f, m.lpHz * std::pow (2.0f, toneAdj)));

        const float preSamples = m.preMs * 0.001f * (float) sr;
        for (int c = 0; c < ch; ++c)
        {
            auto* src = buffer.getReadPointer (c);
            auto* w   = wetBuffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                preDelay.pushSample (c, src[i]);
                w[i] = preDelay.popSample (c, preSamples);
            }
        }

        juce::dsp::AudioBlock<float> wetBlock (wetBuffer.getArrayOfWritePointers(), (size_t) ch, (size_t) n);
        juce::dsp::ProcessContextReplacing<float> wetCtx (wetBlock);
        reverb.process (wetCtx);
        revHp.process (wetCtx);
        revLp.process (wetCtx);

        const float dryG = 1.0f - 0.3f * mix;
        const float wetG = mix * m.gain * 0.6f;
        for (int c = 0; c < ch; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            auto* w = wetBuffer.getReadPointer (c);
            for (int i = 0; i < n; ++i)
                d[i] = d[i] * dryG + w[i] * wetG;
        }
    }

    // 10) Sortie + limiteur de securite
    outGainSm.setTargetValue (juce::Decibels::decibelsToGain (p ("outGain")));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGainSm.getNextValue();
        for (int c = 0; c < ch; ++c) buffer.getWritePointer (c)[i] *= g;
    }

    float prePk = 0.0f;
    for (int c = 0; c < ch; ++c) prePk = juce::jmax (prePk, buffer.getMagnitude (c, 0, n));

    if (on ("limitOn"))
        limiter.process (ctx);
    else if (prePk > 1.0f)
        clipped.store (true);

    if (on ("limitOn") && prePk > 1.6f)   // le limiteur travaille tres fort : on previent
        clipped.store (true);

    float pk = 0.0f;
    for (int c = 0; c < ch; ++c) pk = juce::jmax (pk, buffer.getMagnitude (c, 0, n));
    outputPeak.store (juce::jmax (pk, outputPeak.load()));
}

//==============================================================================
// Auto-calibrage : histogramme des niveaux RMS par bloc (1 dB par case, 0 a -120 dB)
void BraiseProcessor::autoCalibrationStep (const juce::AudioBuffer<float>& raw, int ch, int n)
{
    if (autoStartRequest.exchange (false))
    {
        autoHist.fill (0);
        autoPeak  = 0.0f;
        autoDone  = 0;
        autoTotal = (juce::int64) (sr * 5.0);
        autoProgress.store (0.0f);
        autoState.store (autoListening);
    }
    if (autoState.load() != autoListening) return;

    float rms = 0.0f;
    for (int c = 0; c < ch; ++c)
    {
        autoPeak = juce::jmax (autoPeak, raw.getMagnitude (c, 0, n));
        rms = juce::jmax (rms, raw.getRMSLevel (c, 0, n));
    }
    const int bin = juce::jlimit (0, 120, juce::roundToInt (-juce::Decibels::gainToDecibels (rms, -120.0f)));
    ++autoHist[(size_t) bin];
    autoDone += n;
    autoProgress.store ((float) autoDone / (float) autoTotal);
    if (autoDone < autoTotal) return;

    // Percentiles (en dB) : q = part des blocs plus faibles que la valeur
    int count = 0;
    for (auto v : autoHist) count += v;
    auto percentile = [&] (float q)
    {
        int acc = 0;
        for (int b = 120; b >= 0; --b)
        {
            acc += autoHist[(size_t) b];
            if ((float) acc >= q * (float) count) return (float) -b;
        }
        return 0.0f;
    };

    const float peakDb = juce::Decibels::gainToDecibels (autoPeak, -120.0f);
    const float p10 = percentile (0.10f), p50 = percentile (0.50f), p90 = percentile (0.90f);

    if (peakDb < -60.0f || count == 0)
    {
        autoState.store (autoFailed);
        return;
    }

    // Entree : crete vers -8 dB et passages forts vers -18 dB RMS (on prend le plus prudent)
    const float in = juce::jlimit (-24.0f, 24.0f, juce::jmin (-8.0f - peakDb, -18.0f - p90));
    // Gate : 8 dB au-dessus du bruit de fond, mais toujours 18 dB sous le niveau moyen du jeu
    const float noise = p10 + in, typical = p50 + in;
    const float gateTh = juce::jlimit (-80.0f, -30.0f, juce::jmin (noise + 8.0f, typical - 18.0f));
    // Compression : plus le jeu est irregulier, plus on dose
    const float dyn  = juce::jlimit (0.0f, 40.0f, p90 - juce::jmax (p10, p50 - 20.0f));
    const float comp = juce::jlimit (25.0f, 60.0f, 25.0f + dyn * 1.2f);

    autoInGain.store (std::round (in * 2.0f) / 2.0f);
    autoGate.store (std::round (gateTh));
    autoComp.store (std::round (comp));
    autoState.store (autoReady);
}

//==============================================================================
int BraiseProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String BraiseProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (presets()[(size_t) index].name)
                                                              : juce::String();
}

void BraiseProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms())) return;
    currentProgram = index;

    // On repart des valeurs par defaut, puis on applique le preset
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (rp->getParameterID() != "inGain" && rp->getParameterID() != "outGain")
                rp->setValueNotifyingHost (rp->getDefaultValue());

    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void BraiseProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BraiseProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            currentProgram = state.getProperty ("program", 0);
            apvts.replaceState (state);
        }
}

juce::AudioProcessorEditor* BraiseProcessor::createEditor() { return new BraiseEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BraiseProcessor(); }
