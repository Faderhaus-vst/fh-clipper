#include "ClipperDsp.h"

using namespace juce;

void ClipperDsp::prepare (double sr, int maxBlockSize, int numChannels)
{
    sampleRate = sr;
    maxBlock = jmax (1, maxBlockSize);
    channels = jlimit (1, 2, numChannels);

    for (int k = 0; k < 2; ++k)
    {
        os[k] = std::make_unique<dsp::Oversampling<float>> ((size_t) channels, (size_t) (k + 1),
                                                           dsp::Oversampling<float>::filterHalfBandFIREquiripple, false, true);
        os[k]->initProcessing ((size_t) maxBlock);
    }

    thresholdRun.assign ((size_t) maxBlock, 1.0f);
    kneeRun.assign ((size_t) maxBlock, 1.0f);
    for (auto* v : { &inGain, &outGain, &threshold })
        v->reset (sr, 0.02);
    knee.reset (sr, 0.02);
    reset();
}

void ClipperDsp::reset()
{
    for (auto& o : os)
        if (o != nullptr)
            o->reset();
    first = true;
}

int ClipperDsp::latencyFor (int mode) const noexcept
{
    if (mode <= 0 || os[0] == nullptr)
        return 0;
    return (int) std::lround (os[jmin (mode, 2) - 1]->getLatencyInSamples());
}

void ClipperDsp::process (AudioBuffer<float>& buffer, const Settings& s)
{
    const int numChannels = jmin (channels, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numChannels <= 0 || n <= 0 || os[0] == nullptr)
        return;

    const int mode = jlimit (0, 2, s.oversampling);
    if (mode != activeMode)
    {
        activeMode = mode;
        if (mode > 0)
            os[mode - 1]->reset();
    }

    const float gi = Decibels::decibelsToGain (s.inputDb), go = Decibels::decibelsToGain (s.outputDb);
    const float t = Decibels::decibelsToGain (s.thresholdDb), k = jlimit (0.0f, 6.02f, s.kneeDb);
    if (first)
    {
        inGain.setCurrentAndTargetValue (gi);
        outGain.setCurrentAndTargetValue (go);
        threshold.setCurrentAndTargetValue (t);
        knee.setCurrentAndTargetValue (k);
        first = false;
    }
    inGain.setTargetValue (gi);
    outGain.setTargetValue (go);
    threshold.setTargetValue (t);
    knee.setTargetValue (k);

    // Größere Blöcke als vorbereitet in Stücken verarbeiten
    for (int start = 0; start < n; start += maxBlock)
    {
        const int len = jmin (maxBlock, n - start);
        AudioBuffer<float> part (buffer.getArrayOfWritePointers(), numChannels, start, len);

        float inMax = 0.0f;
        for (int i = 0; i < len; ++i)
        {
            const float g = inGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float v = part.getSample (ch, i) * g;
                part.setSample (ch, i, v);
                inMax = jmax (inMax, std::abs (v));
            }
            const float th = threshold.getNextValue();
            thresholdRun[(size_t) i] = th;
            kneeRun[(size_t) i] = th * std::pow (10.0f, -knee.getNextValue() * 0.05f);
        }

        if (mode == 0)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto* x = part.getWritePointer (ch);
                for (int i = 0; i < len; ++i)
                    x[i] = clip (x[i], thresholdRun[(size_t) i], kneeRun[(size_t) i]);
            }
        }
        else
        {
            dsp::AudioBlock<float> block (part);
            auto up = os[mode - 1]->processSamplesUp (block);
            const int factor = 1 << mode;
            for (size_t ch = 0; ch < up.getNumChannels(); ++ch)
            {
                auto* x = up.getChannelPointer (ch);
                for (size_t i = 0; i < up.getNumSamples(); ++i)
                {
                    const size_t base = i / (size_t) factor;
                    x[i] = clip (x[i], thresholdRun[base], kneeRun[base]);
                }
            }
            os[mode - 1]->processSamplesDown (block);
        }

        // harte Grenze am Threshold (fängt das Überschwingen der Filter ab), dann Output
        float outMax = 0.0f;
        for (int i = 0; i < len; ++i)
        {
            const float th = thresholdRun[(size_t) i];
            const float g = outGain.getNextValue();
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float y = jlimit (-th, th, part.getSample (ch, i));
                outMax = jmax (outMax, std::abs (y));
                part.setSample (ch, i, y * g);
            }
        }

        dyn::Meter::raise (meter.input, inMax);
        dyn::Meter::raise (meter.output, outMax);
        dyn::Meter::raise (meter.reduction, jmax (0.0f, dyn::toDb (inMax) - dyn::toDb (outMax)));
    }
}
