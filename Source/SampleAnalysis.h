#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "PitchDetector.h"

// Analyse eines Samples fuer die Library: Grundton und Kategorie.
// Reihenfolge: zuerst der Dateiname (Packs beschriften bewusst), sonst der Klang.
namespace SampleAnalysis
{
    inline constexpr float noRoot = -1000.0f;

    struct Result
    {
        float rootMidi = noRoot;     // roher MIDI-Wert (C3 = 60), noRoot = kein Ton
        bool  rootFromName = false;
        juce::String category;       // eine aus categories()
    };

    // Kategorien in Anzeige-Reihenfolge
    const juce::StringArray& categories();

    // Tonart im Dateinamen ("Chord_Hit_Dm" -> D3, "Kick_F" -> F3, "Lead_C2" -> C2). -1 wenn keine
    int rootFromFileName (const juce::String& name);

    // Kategorie nur aus dem Namen (leer wenn keine Treffer)
    juce::String categoryFromName (const juce::String& name);

    // Vollstaendige Analyse (Buffer: 1 oder 2 Kanaele)
    Result analyse (const juce::AudioBuffer<float>& buffer, double sampleRate, const juce::String& name);

    // Kurzname einer Tonhoehe ohne Oktave ("F", "C#")
    juce::String pitchClassName (float midi);
}
