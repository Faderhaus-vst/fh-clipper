// Messprogramm für FH Clipper - läuft im Release-CI, Release nur wenn alles grün ist.
#include "ClipperDsp.h"
#include "PbTest.h"
#include <memory>

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    std::unique_ptr<ClipperDsp> make (int channels = 2)
    {
        auto d = std::make_unique<ClipperDsp>();
        d->prepare (sr, 512, channels);
        return d;
    }

    /** In Host-artigen Blöcken (wechselnde Größe) verarbeiten. */
    void run (ClipperDsp& d, Buffer& x, const ClipperDsp::Settings& s)
    {
        const int sizes[] = { 512, 100, 333, 1, 512 };
        int start = 0, k = 0;
        while (start < x.getNumSamples())
        {
            const int len = juce::jmin (sizes[k++ % 5], x.getNumSamples() - start);
            juce::AudioBuffer<float> view (x.getArrayOfWritePointers(), x.getNumChannels(), start, len);
            d.process (view, s);
            start += len;
        }
    }
}

int main()
{
    Report r ("FH Clipper");

    // Pegel überschreitet nie den Threshold: Rauschen +12 dB, alle Thresholds/Knees/Oversampling-Stufen
    {
        float worst = -100.0f;
        int cases = 0;
        for (float th : { -20.0f, -6.0f, 0.0f, 6.0f })
            for (float kn : { 0.0f, 3.0f, 6.0f })
                for (int osMode : { 0, 1, 2 })
                {
                    auto d = make();
                    ClipperDsp::Settings s;
                    s.thresholdDb = th;
                    s.kneeDb = kn;
                    s.inputDb = 12.0f;
                    s.oversampling = osMode;
                    auto x = noise (0.5, sr, 1.0f, 2, ++cases);
                    run (*d, x, s);
                    worst = juce::jmax (worst, peakDb (x) - th);
                }
        r.check (worst <= 0.0001f, "nie über dem Threshold (" + juce::String (cases) + " Fälle, Rauschen +12 dB): höchstens "
                                       + fmt (worst, 5) + " dB darüber");
    }

    // unter dem Threshold: bitgenau, Latenz 0 (ohne Oversampling)
    {
        auto d = make();
        ClipperDsp::Settings s;
        s.kneeDb = 6.0f;
        auto x = sine (440.0, 0.5, sr, 0.4f);   // -8 dB, Knie beginnt bei -6
        const auto original = x;
        run (*d, x, s);
        float diff = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - original.getSample (0, i)));
        r.check (diff == 0.0f && d->getLatencySamples() == 0, "unter dem Knie: bitgenau, Latenz 0");
    }

    // harter Clip: Spitze genau am Threshold
    {
        auto d = make();
        ClipperDsp::Settings s;
        s.thresholdDb = -6.0f;
        auto x = sine (1000.0, 0.5, sr, 1.0f);
        run (*d, x, s);
        r.check (near (peakDb (x, 4800), -6.0f, 0.01f), "Knee 0, Ton 6 dB über Threshold: Spitze " + fmt (peakDb (x, 4800)) + " dB");
    }

    // Knee wirkt: Ton 1 dB unter dem Threshold wird mit Knee 6 dB leiser, mit Knee 0 nicht
    {
        ClipperDsp::Settings s;
        s.thresholdDb = -6.0f;
        float level[2] {};
        for (int k = 0; k < 2; ++k)
        {
            s.kneeDb = k == 0 ? 0.0f : 6.0f;
            auto d = make();
            auto x = sine (1000.0, 0.5, sr, juce::Decibels::decibelsToGain (-7.0f));
            run (*d, x, s);
            level[k] = peakDb (x, 4800);
        }
        const float expected = dyn::toDb (ClipperDsp::clip (juce::Decibels::decibelsToGain (-7.0f), juce::Decibels::decibelsToGain (-6.0f),
                                                            juce::Decibels::decibelsToGain (-12.0f)));
        r.check (near (level[0], -7.0f, 0.01f), "Knee 0: -7 dB bleibt -7 dB (" + fmt (level[0]) + ")");
        r.check (near (level[1], expected, 0.01f) && level[1] < -7.3f,
                 "Knee 6 dB: -7 dB wird weich auf " + fmt (level[1]) + " dB gedrückt (Kennlinie " + fmt (expected) + ")");
    }

    // Input / Output
    {
        auto d = make();
        ClipperDsp::Settings s;
        s.inputDb = 6.0f;
        s.outputDb = -3.0f;
        s.thresholdDb = 0.0f;
        auto x = sine (1000.0, 0.5, sr, 0.25f);   // -12 -> +6 -> -6 dB, kein Clip
        run (*d, x, s);
        r.check (near (peakDb (x, 4800), -12.04f + 3.0f, 0.02f), "Input +6 / Output -3: " + fmt (peakDb (x, 4800)) + " dB (soll -9,0)");

        auto d2 = make();
        s.inputDb = 20.0f;
        s.outputDb = -6.0f;
        auto y = sine (1000.0, 0.5, sr, 0.25f);
        run (*d2, y, s);
        r.check (near (peakDb (y, 4800), -6.0f, 0.02f), "Input +20 treibt in den Clip, Output -6 danach: " + fmt (peakDb (y, 4800)) + " dB");
    }

    // Oversampling: Latenz gemeldet = gemessen, weniger Aliasing
    {
        for (int osMode : { 1, 2 })
        {
            auto d = make();
            ClipperDsp::Settings s;
            s.oversampling = osMode;
            auto x = impulse (4096, 100);
            x.applyGain (0.1f);
            run (*d, x, s);
            const int got = indexOfPeak (x) - 100;
            r.check (got == d->getLatencySamples() && got == d->latencyFor (osMode) && got > 0,
                     juce::String (1 << osMode) + "x Oversampling: Latenz " + juce::String (got) + " Samples gemessen = gemeldet");
        }

        float alias[3] {};
        for (int osMode : { 0, 1, 2 })
        {
            auto d = make();
            ClipperDsp::Settings s;
            s.thresholdDb = -12.0f;
            s.oversampling = osMode;
            auto x = sine (5000.0, 1.0, sr, 1.0f);
            run (*d, x, s);
            // 7. Harmonische (35 kHz) spiegelt nach 13 kHz, 9. (45 kHz) nach 3 kHz - beide gibt es nur durch Aliasing
            alias[osMode] = juce::jmax (toDb (magnitudeAt (x, 13000.0, sr, 0, 4800, 38400)), toDb (magnitudeAt (x, 3000.0, sr, 0, 4800, 38400)));
        }
        // Die harte Grenze nach dem Herunterrechnen (garantiert den Threshold) schneidet das Überschwingen der Filter
        // ab und erzeugt selbst etwas Aliasing - daher rund 10 dB weniger statt mehr, 4x kaum besser als 2x.
        r.check (alias[2] < alias[0] - 8.0f && alias[1] < alias[0] - 8.0f,
                 "Aliasing (5-kHz-Ton hart geclippt): aus " + fmt (alias[0], 1) + " dB, 2x " + fmt (alias[1], 1) + " dB, 4x " + fmt (alias[2], 1) + " dB");
    }

    // Mono, keine ungültigen Werte, Stille bleibt still
    {
        auto d = make (1);
        ClipperDsp::Settings s;
        s.thresholdDb = -10.0f;
        s.oversampling = 2;
        auto m = noise (0.5, sr, 1.0f, 1);
        run (*d, m, s);
        r.check (allFinite (m) && peakDb (m) <= -10.0f + 0.0001f, "Mono mit 4x Oversampling: hält den Threshold");

        auto d2 = make();
        s.inputDb = 20.0f;
        s.outputDb = 20.0f;
        s.kneeDb = 6.0f;
        auto x = noise (0.5, sr, 1.0f);
        run (*d2, x, s);
        r.check (allFinite (x), "Input/Output +20 dB, lautes Rauschen: keine ungültigen Werte");
        auto q = silence (0.5, sr);
        run (*d2, q, s);
        r.check (peak (q, 200) < 1.0e-6f, "Stille bleibt still");
    }

    return r.finish();
}
