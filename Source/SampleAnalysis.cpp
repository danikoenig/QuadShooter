#include "SampleAnalysis.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace SampleAnalysis
{

const juce::StringArray& categories()
{
    static const juce::StringArray c { "Kick", "Snare", "Clap", "Hat", "Perc", "Bass", "Tonal", "Vox", "FX" };
    return c;
}

juce::String pitchClassName (float midi)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int pc = ((int) std::round (midi) % 12 + 12) % 12;
    return names[pc];
}

int rootFromFileName (const juce::String& name)
{
    // Tokens wie "Dm", "G", "C#m", "Ebmaj", "F#min", "C3" (nicht das erste Wort, das ist meist der Pack-Name)
    auto tokens = juce::StringArray::fromTokens (name, "_- .()[]", "");
    tokens.removeEmptyStrings();
    for (int i = tokens.size() - 1; i >= 1; --i)
    {
        const auto t = tokens[i];
        if (t.length() >= 2 && t.length() <= 4 && t.containsAnyOf ("0123456789"))
            if (const int withOct = PitchDetector::parseNoteName (t); withOct >= 0)
                return withOct;

        const auto letter = juce::CharacterFunctions::toUpperCase (t[0]);
        if (letter < 'A' || letter > 'G')
            continue;
        auto rest = t.substring (1);
        int acc = 0;
        const auto sharp = juce::String::fromUTF8 ("\xe2\x99\xaf");
        if (rest.startsWith ("#"))            { acc = 1;  rest = rest.substring (1); }
        else if (rest.startsWith (sharp))     { acc = 1;  rest = rest.substring (1); }
        else if (rest.startsWith ("b") && ! rest.startsWithIgnoreCase ("bass")) { acc = -1; rest = rest.substring (1); }
        const auto r = rest.toLowerCase();
        const bool isKey = r.isEmpty() || r == "m" || r == "min" || r == "minor" || r == "maj" || r == "major" || r == "dur" || r == "moll";
        if (! isKey || (t[0] != letter && r.isEmpty()))   // einzelnes kleines "a" o.ae. ignorieren
            continue;
        static const int pcs[] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        const int pc = (pcs[letter - 'A'] + acc + 12) % 12;
        return 60 + pc;   // Oktave 3
    }
    return -1;
}

juce::String categoryFromName (const juce::String& name)
{
    const auto lower = name.toLowerCase();
    auto tokens = juce::StringArray::fromTokens (lower, "_- .()[]0123456789", "");
    tokens.removeEmptyStrings();

    auto hasToken = [&] (std::initializer_list<const char*> words)
    {
        for (auto w : words)
            if (tokens.contains (w)) return true;
        return false;
    };
    auto hasPart = [&] (std::initializer_list<const char*> words)
    {
        for (auto w : words)
            if (lower.contains (w)) return true;
        return false;
    };

    // Reihenfolge ist wichtig: "Bass Drum" ist eine Kick, "Chord_Hit" ein tonaler Sound
    if (hasPart ({ "vocal", "vox", "voice", "chant", "shout", "acapella", "adlib" }))                     return "Vox";
    if (hasPart ({ "riser", "impact", "sweep", "downlifter", "uplifter", "whoosh", "noise", "sfx" })
        || hasToken ({ "fx" }))                                                                           return "FX";
    if (hasPart ({ "kick", "bassdrum", "bass drum", "bass_drum" }) || hasToken ({ "bd", "kik", "kck" }))  return "Kick";
    if (hasPart ({ "snare", "snr" }) || hasToken ({ "sd" }))                                              return "Snare";
    if (hasPart ({ "clap", "clp", "snap" }))                                                              return "Clap";
    if (hasPart ({ "hihat", "hi-hat", "hi hat", "hat", "ride", "crash", "cymbal", "shaker" })
        || hasToken ({ "hh", "oh", "ch", "cym", "shk" }))                                                 return "Hat";
    if (hasPart ({ "perc", "tom", "rim", "conga", "bongo", "clave", "cowbell", "tamb", "block", "tabla", "wood" })) return "Perc";
    if (hasPart ({ "808", "bass", "reese" }) || hasToken ({ "sub" }))                                     return "Bass";
    if (hasPart ({ "chord", "stab", "keys", "piano", "pluck", "synth", "lead", "bell", "pad", "organ", "rhodes",
                   "guitar", "string", "brass", "horn", "arp", "mallet", "marimba" }) || hasToken ({ "key" })) return "Tonal";
    return {};
}

namespace
{
    struct Features
    {
        double seconds = 0.0;
        float centroid = 0.0f;     // Hz
        float lowRatio = 0.0f;     // Anteil der Energie unter 150 Hz
        float highRatio = 0.0f;    // Anteil ueber 6 kHz
        float tail = 0.0f;         // Pegel des letzten Viertels relativ zum Peak
    };

    Features measure (const juce::AudioBuffer<float>& buffer, double sr)
    {
        Features f;
        const int n = buffer.getNumSamples();
        f.seconds = n / juce::jmax (1.0, sr);
        if (n < 64) return f;

        // Mono
        std::vector<float> mono ((size_t) n, 0.0f);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < n; ++i)
                mono[(size_t) i] += buffer.getSample (ch, i) / (float) buffer.getNumChannels();

        // Onset: erstes Sample ueber 10 % des Peaks
        float peak = 0.0f;
        for (auto v : mono) peak = juce::jmax (peak, std::abs (v));
        if (peak < 1e-5f) return f;
        int onset = 0;
        while (onset < n && std::abs (mono[(size_t) onset]) < peak * 0.1f) ++onset;

        // Spektrum ueber die ersten ~180 ms ab Onset (zwei Fenster gemittelt)
        constexpr int order = 12, size = 1 << order;
        juce::dsp::FFT fft (order);
        juce::dsp::WindowingFunction<float> win (size, juce::dsp::WindowingFunction<float>::hann);
        std::vector<float> mag (size / 2, 0.0f);
        for (int w = 0; w < 2; ++w)
        {
            std::vector<float> data (size * 2, 0.0f);
            const int start = onset + w * size / 2;
            for (int i = 0; i < size && start + i < n; ++i)
                data[(size_t) i] = mono[(size_t) (start + i)];
            win.multiplyWithWindowingTable (data.data(), size);
            fft.performFrequencyOnlyForwardTransform (data.data());
            for (int k = 0; k < size / 2; ++k)
                mag[(size_t) k] += data[(size_t) k] * data[(size_t) k];
        }
        double sum = 0.0, weighted = 0.0, low = 0.0, high = 0.0;
        for (int k = 1; k < size / 2; ++k)
        {
            const double hz = k * sr / size;
            const double e = mag[(size_t) k];
            sum += e; weighted += e * hz;
            if (hz < 150.0) low += e;
            if (hz > 6000.0) high += e;
        }
        if (sum > 0.0)
        {
            f.centroid = (float) (weighted / sum);
            f.lowRatio = (float) (low / sum);
            f.highRatio = (float) (high / sum);
        }

        // Ausklang
        const int q = juce::jmax (1, (n - onset) / 4);
        double t = 0.0;
        for (int i = n - q; i < n; ++i) t += std::abs (mono[(size_t) i]);
        f.tail = (float) (t / q) / peak;
        return f;
    }
}

Result analyse (const juce::AudioBuffer<float>& buffer, double sampleRate, const juce::String& name)
{
    Result r;

    // --- Grundton: Name zuerst, sonst Tonerkennung
    PitchResult det;
    if (const int nameRoot = rootFromFileName (name); nameRoot >= 0)
    {
        r.rootMidi = (float) nameRoot;
        r.rootFromName = true;
    }
    else
    {
        det = PitchDetector::detect (buffer, sampleRate);
        if (det.tonal)
            r.rootMidi = det.midi;
    }

    // --- Kategorie: Name zuerst, sonst Klang
    r.category = categoryFromName (name);
    if (r.category.isEmpty())
    {
        const auto f = measure (buffer, sampleRate);
        const bool tonal = r.rootMidi > noRoot + 1.0f;
        const bool lowPitch = tonal && r.rootMidi < 48.0f;          // unter C2

        if (f.lowRatio > 0.45f || lowPitch)
            r.category = f.seconds < 0.9 ? "Kick" : "Bass";
        else if (f.centroid > 6000.0f || f.highRatio > 0.45f)
            r.category = "Hat";
        else if (tonal)
            r.category = "Tonal";
        else if (f.seconds > 2.0)
            r.category = "FX";
        else if (f.centroid > 1500.0f && f.lowRatio < 0.2f)
            r.category = "Snare";
        else
            r.category = "Perc";
    }
    return r;
}

} // namespace SampleAnalysis
