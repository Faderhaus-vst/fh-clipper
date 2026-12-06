#include "PbPlugin.h"
#include "ClipperDsp.h"
#include "ClipperDisplay.h"

using namespace juce;

/** FH Clipper: Threshold, Knee, Input, Output, Oversampling. Ohne Oversampling keine Latenz. */
class ClipperProcessor : public pb::Processor
{
public:
    ClipperProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::floatParam ("threshold", "param.threshold", -20.0f, 6.0f, 0.0f, "dB", -20.0f, 1));   // linear
        layout.add (pb::dbParam ("knee", "param.knee", 0.0f, 6.0f, 0.0f));
        layout.add (pb::dbParam ("input", "param.input", -20.0f, 20.0f, 0.0f));
        layout.add (pb::dbParam ("output", "param.output", -20.0f, 20.0f, 0.0f));
        layout.add (pb::choiceParam ("oversampling", "param.oversampling", { "choice.oversampling.off", String::fromUTF8 ("2×"), String::fromUTF8 ("4×") }, 0));
        return layout;
    }

    StringArray getEditorParameters() const override { return { "threshold", "knee", "input", "output", "oversampling" }; }
    Colour getPluginColour() const override { return Colour (0xFFFF8A5C); }   // Schema §4: Clipper
    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Threshold 0 dB, Knee 0, Input 0, Output 0, Oversampling Aus). Oversampling: 0 Aus, 1 2x, 2 4x.
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Drums", "Spitzen kappen",        { { "threshold", -1 },   { "knee", 2 }, { "oversampling", 1 } } },
            { "Drums", "Drums lauter",          { { "threshold", -1 },   { "knee", 1 }, { "input", 4 }, { "oversampling", 1 } } },
            { "Drums", "Snare knallt",          { { "threshold", -3 },   { "input", 6 }, { "oversampling", 2 } } },

            { "Bass", "Bass dichter",           { { "threshold", -3 },   { "knee", 3 }, { "input", 5 }, { "output", -2 }, { "oversampling", 1 } } },

            { "Master", "Master sicher",        { { "threshold", -0.3f }, { "knee", 1 }, { "oversampling", 2 } } },
            { "Master", "Master laut",          { { "threshold", -0.3f }, { "knee", 2 }, { "input", 4 }, { "oversampling", 2 } } },

            { "Kreativ", "Weich gedrückt",      { { "threshold", -9 },   { "knee", 6 }, { "input", 6 } } },
            { "Kreativ", "Hart abgeschnitten",  { { "threshold", -12 },  { "input", 18 }, { "output", -6 } } },
        };
    }

    // Anzeige: Meter-Panel IN/OUT (LED mit Peak-Hold) und Welle mit Threshold-Linien (Schema 7a, 6.11)
    std::unique_ptr<Component> createDisplay() override
    {
        return std::make_unique<ClipperDisplay> ([this] { return settings(); }, *this);
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
        setDspLatency (dsp.latencyFor ((int) param ("oversampling")));
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override
    {
        dsp.process (buffer, settings());
        setDspLatency (dsp.getLatencySamples());
    }

private:
    ClipperDsp::Settings settings() const
    {
        ClipperDsp::Settings s;
        s.thresholdDb = param ("threshold");
        s.kneeDb = param ("knee");
        s.inputDb = param ("input");
        s.outputDb = param ("output");
        s.oversampling = (int) param ("oversampling");
        return s;
    }

    ClipperDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClipperProcessor(); }
