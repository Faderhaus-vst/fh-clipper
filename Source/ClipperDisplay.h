#pragma once

// Anzeige von FH Clipper im Alu-Design v2 (Schema 7a, 6.6, 6.11; Soll-Bild clipper.png):
//   links das Kit-Meter-Panel pb::MeterPanel (96 px): LED-Ketten IN und OUT mit Peak-Hold, Skala 0 ... −36 dB
//   rechts die Welle: Testsinus vor dem Clipper (nach Input) in weiß, nach dem Clipper (vor Output) in pc mit Fläche,
//         Threshold-Linien oben und unten gestrichelt in pc, Beschriftung „THRESHOLD 0.0 dB“ oben links in pc.
// Farben nur aus dem Alu-Theme oder der Plugin-Farbe pc.

#include "PbPlugin.h"
#include "PbLayout.h"
#include "ClipperDsp.h"

class ClipperDisplay : public juce::Component, private juce::Timer
{
public:
    /** settings: aktuelle Werte (Message-Thread); processor liefert die Spitzen IN/OUT für das Meter-Panel. */
    ClipperDisplay (std::function<ClipperDsp::Settings()> settingsFn, pb::Processor& processor)
        : meters (pb::MeterPanel::inOut (processor, -36.0f))
    {
        addAndMakeVisible (*meters);
        pb::setTooltipKey (*meters, "tip.meters");   // MeterPanel ist SettableTooltipClient (Kit 65bd058)
        addAndMakeVisible (wave);
        wave.settings = std::move (settingsFn);
        // Bilder (PB_DEMO): Meter mit typischen Werten statt leer
        if (juce::SystemStats::getEnvironmentVariable ("PB_DEMO", {}).isNotEmpty())
        {
            meters->setLevels (0, -4.0f, -2.5f);
            meters->setLevels (1, -7.5f, -6.0f);
        }
        startTimerHz (30);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        meters->setBounds (r.removeFromLeft (meterPanelWidth));
        r.removeFromLeft (gap);
        wave.setBounds (r);
    }

    static constexpr int meterPanelWidth = 96, gap = 8;

private:
    //==============================================================================
    /** Welle vorher (weiß) und nachher (pc mit Fläche), Threshold-Linien. */
    struct WaveDisplay : public pb::Display
    {
        std::function<ClipperDsp::Settings()> settings;
        static constexpr float rangeDb = 4.6f;   // senkrecht: Testsinus füllt ~93 % der Höhe

        juce::Rectangle<float> plot() const   { return wellArea().reduced (0.0f, 12.0f); }
        float yFor (float v) const            { const auto p = plot(); return p.getCentreY() - v / juce::Decibels::decibelsToGain (rangeDb) * p.getHeight() * 0.5f; }

        void paintBackground (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour) override
        {
            g.setColour (t.gridStrong);
            g.fillRect (juce::Rectangle<float> (area.getX(), yFor (0.0f), area.getWidth(), 1.0f));
        }

        void paintContent (juce::Graphics& g, juce::Rectangle<float> area, const ds::AluTheme& t, juce::Colour pc) override
        {
            const auto s = settings();
            const float in = juce::Decibels::decibelsToGain (s.inputDb + 4.0f);   // Testsinus mit +4 dBFS Spitze
            const float thr = juce::Decibels::decibelsToGain (s.thresholdDb);
            const float kneeStart = juce::Decibels::decibelsToGain (s.thresholdDb - s.kneeDb);

            // Fläche zwischen den Threshold-Linien (Bereich ohne Begrenzung)
            g.setColour (pc.withAlpha (0.07f));
            g.fillRect (juce::Rectangle<float> (area.getX(), yFor (thr), area.getWidth(), yFor (-thr) - yFor (thr)));

            juce::Path before, after, fill;
            constexpr int n = 240;
            constexpr float periods = 2.5f;
            const float zero = yFor (0.0f);
            for (int i = 0; i <= n; ++i)
            {
                const float x = area.getX() + area.getWidth() * (float) i / (float) n;
                const float v = in * std::sin (juce::MathConstants<float>::twoPi * periods * (float) i / (float) n);
                const float c = juce::jmin (thr, std::abs (ClipperDsp::clip (v, thr, kneeStart))) * (v < 0.0f ? -1.0f : 1.0f);
                if (i == 0) { before.startNewSubPath (x, yFor (v)); after.startNewSubPath (x, yFor (c)); fill.startNewSubPath (x, zero); }
                else        { before.lineTo (x, yFor (v)); after.lineTo (x, yFor (c)); }
                fill.lineTo (x, yFor (c));
            }
            fill.lineTo (area.getRight(), zero);
            fill.closeSubPath();

            g.setColour (t.reference.withMultipliedAlpha (3.0f));   // weiß ~25 % (7a: Referenzlinien 18-30 %)
            g.strokePath (before, juce::PathStrokeType (1.5f));
            g.setColour (pc.withAlpha (0.18f));
            g.fillPath (fill);
            ds::alu::strokeGlow (g, after, pc, 2.0f, 2.2f);

            // Threshold-Linien gestrichelt 1,5 px pc, Muster 5/4
            for (float y : { yFor (thr), yFor (-thr) })
            {
                juce::Path line, dashed;
                line.startNewSubPath (area.getX(), y);
                line.lineTo (area.getRight(), y);
                const float dashes[] = { 5.0f, 4.0f };
                juce::PathStrokeType (1.5f).createDashedStroke (dashed, line, dashes, 2);
                g.setColour (pc);
                g.fillPath (dashed);
            }

            drawStatus (g, area, pb::tr ("param.threshold") + " " + pb::signedValue (s.thresholdDb, 1, true) + " dB",
                        juce::Justification::topLeft);
        }
    };

    void timerCallback() override   { wave.repaint(); }

    std::unique_ptr<pb::MeterPanel> meters;
    WaveDisplay wave;
};
