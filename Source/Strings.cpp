// FH Clipper: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.threshold",    "Threshold",    "Threshold" },
        { "param.knee",         "Knee",         "Knee" },
        { "param.input",        "Input",        "Input" },
        { "param.output",       "Output",       "Output" },
        { "param.oversampling", "Oversampling", "Oversampling" },

        // Auswahl
        { "choice.oversampling.off", "Off",     "Aus" },

        // Anzeige
        { "tip.meters", "Input and output level with peak hold - click to reset the hold",
                        "Pegel am Ein- und Ausgang mit Spitzenwert - Klick setzt den Spitzenwert zurück" },

        // Werks-Presets (Kategorie Kreativ steht im Kit)
        { "Spitzen kappen",     "Shave Peaks",  "Spitzen kappen" },
        { "Drums lauter",       "Louder Drums", "Drums lauter" },
        { "Snare knallt",       "Snare Crack",  "Snare knallt" },
        { "Bass dichter",       "Denser Bass",  "Bass dichter" },
        { "Master sicher",      "Safe Master",  "Master sicher" },
        { "Master laut",        "Loud Master",  "Master laut" },
        { "Weich gedrückt",     "Soft Squash",  "Weich gedrückt" },
        { "Hart abgeschnitten", "Hard Cut",     "Hart abgeschnitten" },
    };
    return table;
}
