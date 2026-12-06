#pragma once

#include "DynCore.h"
#include <juce_dsp/juce_dsp.h>

/**
    DSP von FH Clipper: begrenzt jede Spitze auf den Threshold, hart oder mit weichem Knie.

      Input -> Clip -> (bei Oversampling: hoch- und wieder heruntergerechnet) -> harte Grenze am Threshold -> Output

    Kennlinie (Betrag): bis k0 = Threshold - Knee unverändert, darüber k0 + (T - k0) * tanh((x - k0) / (T - k0)):
    Steigung 1 am Knie-Anfang, nähert sich dem Threshold, erreicht ihn nie. Knee 0 = harter Clip.
    Das Herunterrechnen nach dem Oversampling kann Spitzen minimal über den Threshold heben - die harte Grenze
    danach fängt das ab: der Ausgang (vor Output) liegt nie über dem Threshold.

    Oversampling Aus: Latenz 0. 2x/4x: FIR-Halbbandfilter, Latenz 31 bzw. 38 Samples (getLatencySamples).
    Aliasing sinkt damit um rund 10 dB - mehr verhindert die harte Grenze, die den Threshold garantiert.
*/
class ClipperDsp
{
public:
    struct Settings
    {
        float thresholdDb = 0.0f;   // -20..+6
        float kneeDb = 0.0f;        // 0..6
        float inputDb = 0.0f;       // -20..+20
        float outputDb = 0.0f;      // -20..+20
        int oversampling = 0;       // 0 = aus, 1 = 2x, 2 = 4x
    };

    /** Kennlinie für einen Betrag (linear), Threshold/Knee linear bzw. in dB. */
    static float clip (float x, float threshold, float kneeStart) noexcept
    {
        const float a = std::abs (x);
        if (a <= kneeStart)
            return x;
        const float span = threshold - kneeStart;
        const float y = span > 1.0e-6f ? kneeStart + span * std::tanh ((a - kneeStart) / span) : threshold;
        return x < 0.0f ? -y : y;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    /** Latenz in Samples für eine Oversampling-Stufe. */
    int latencyFor (int oversampling) const noexcept;
    int getLatencySamples() const noexcept { return latencyFor (activeMode); }

    dyn::Meter meter;   // input nach Input-Gain, output vor Output-Gain, reduction = stärkste Begrenzung in dB

private:
    double sampleRate = 44100.0;
    int maxBlock = 512, channels = 2, activeMode = 0;
    bool first = true;
    std::unique_ptr<juce::dsp::Oversampling<float>> os[2];   // 2x, 4x
    std::vector<float> thresholdRun, kneeRun;                 // Werte je Sample (Grundrate)
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inGain { 1.0f }, outGain { 1.0f }, threshold { 1.0f };
    juce::SmoothedValue<float> knee { 0.0f };
};
