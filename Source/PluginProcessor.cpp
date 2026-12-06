#include "PluginProcessor.h"
#include "PluginEditor.h"

GlueProcessor::GlueProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pGlue = apvts.getRawParameterValue ("glue");
    pGrit = apvts.getRawParameterValue ("grit");
    pMood = apvts.getRawParameterValue ("mood");
    pTone = apvts.getRawParameterValue ("tone");
    pMix  = apvts.getRawParameterValue ("mix");
    pOut  = apvts.getRawParameterValue ("output");
    pPhys = apvts.getRawParameterValue ("physics");
    pSag  = apvts.getRawParameterValue ("sag");
    pSpread = apvts.getRawParameterValue ("spread");
    pBypass = apvts.getRawParameterValue ("bypass");
}

juce::AudioProcessorValueTreeState::ParameterLayout GlueProcessor::createLayout()
{
    using P = juce::AudioParameterFloat;
    using ID = juce::ParameterID;
    juce::NormalisableRange<float> pct (0.0f, 100.0f, 0.1f);
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    v.push_back (std::make_unique<P> (ID { "glue", 1 }, "Glue", pct, 50.0f));
    v.push_back (std::make_unique<P> (ID { "grit", 1 }, "Grit", pct, 0.0f));
    v.push_back (std::make_unique<P> (ID { "mood", 1 }, "Mood", pct, 50.0f));
    v.push_back (std::make_unique<P> (ID { "tone", 1 }, "Tone", pct, 50.0f));
    v.push_back (std::make_unique<P> (ID { "mix", 1 }, "Mix", pct, 100.0f));
    v.push_back (std::make_unique<P> (ID { "output", 1 }, "Output",
                                      juce::NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f));
    v.push_back (std::make_unique<P> (ID { "physics", 1 }, "Physics", pct, 30.0f));
    v.push_back (std::make_unique<P> (ID { "sag", 1 }, "Sag", pct, 0.0f));
    v.push_back (std::make_unique<P> (ID { "spread", 1 }, "Spread", pct, 70.0f));
    v.push_back (std::make_unique<juce::AudioParameterBool> (ID { "bypass", 1 }, "Bypass", false));
    return { v.begin(), v.end() };
}

bool GlueProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void GlueProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    bypassStep = (float) (1.0 / (0.02 * sampleRate));
    bypassMix = *pBypass > 0.5f ? 1.0f : 0.0f;
    dryCopy.setSize (2, juce::jmax (1, samplesPerBlock));
    for (auto* s : { &sGlue, &sGrit, &sMood, &sTone, &sMix, &sOut, &sPhys, &sSag, &sSpread })
        s->reset (sampleRate, 0.05);
    sGlue.setCurrentAndTargetValue (*pGlue);
    sGrit.setCurrentAndTargetValue (*pGrit);
    sMood.setCurrentAndTargetValue (*pMood);
    sTone.setCurrentAndTargetValue (*pTone);
    sMix.setCurrentAndTargetValue (*pMix);
    sOut.setCurrentAndTargetValue (*pOut);
    sPhys.setCurrentAndTargetValue (*pPhys);
    sSag.setCurrentAndTargetValue (*pSag);
    sSpread.setCurrentAndTargetValue (*pSpread);
    dsp.prepare (sampleRate);
}

void GlueProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int nch = buffer.getNumChannels();
    if (nch == 0) return;

    sGlue.setTargetValue (*pGlue); sGrit.setTargetValue (*pGrit);
    sMood.setTargetValue (*pMood); sTone.setTargetValue (*pTone);
    sMix.setTargetValue (*pMix);   sOut.setTargetValue (*pOut);
    sPhys.setTargetValue (*pPhys); sSag.setTargetValue (*pSag); sSpread.setTargetValue (*pSpread);

    float* L = buffer.getWritePointer (0);
    float* R = nch > 1 ? buffer.getWritePointer (1) : nullptr;

    // bypass: the DSP keeps running (no stale state on return), the output crossfades to the dry input
    const bool byp = *pBypass > 0.5f;
    const bool fading = byp || bypassMix > 0.0f;
    if (fading)
    {
        if (dryCopy.getNumSamples() < n) dryCopy.setSize (2, n, false, false, true);   // host exceeded its block size
        for (int c = 0; c < juce::jmin (2, nch); ++c) dryCopy.copyFrom (c, 0, buffer, c, 0, n);
    }

    constexpr int sub = 32;   // les coefficients sont recalculés tous les 32 échantillons
    double maxGr = 0;
    for (int start = 0; start < n; start += sub)
    {
        const int len = std::min (sub, n - start);
        dviance::GlueDSP::Params p;
        p.glue  = sGlue.skip (len);
        p.grit  = sGrit.skip (len);
        p.mood  = sMood.skip (len);
        p.tone  = sTone.skip (len);
        p.mix   = sMix.skip (len);
        p.outDb = sOut.skip (len);
        p.physics = sPhys.skip (len);
        p.sag   = sSag.skip (len);
        p.spread = sSpread.skip (len);
        dsp.setParams (p);

        for (int i = start; i < start + len; ++i)
        {
            float l = L[i];
            float r = R ? R[i] : l;
            dsp.processSample (l, r);
            L[i] = l;
            if (R) R[i] = r;
            maxGr = std::max (maxGr, dsp.getGainReductionDb());
        }
    }
    if (fading)
    {
        for (int i = 0; i < n; ++i)
        {
            bypassMix = juce::jlimit (0.0f, 1.0f, bypassMix + (byp ? bypassStep : -bypassStep));
            if (bypassMix <= 0.0f) continue;
            L[i] += (dryCopy.getSample (0, i) - L[i]) * bypassMix;
            if (R) R[i] += (dryCopy.getSample (1, i) - R[i]) * bypassMix;
        }
        if (byp && bypassMix >= 1.0f) maxGr = 0;
    }
    grMeterDb.store ((float) maxGr);
}

juce::AudioProcessorEditor* GlueProcessor::createEditor() { return new GlueEditor (*this); }

void GlueProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GlueProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new GlueProcessor(); }
