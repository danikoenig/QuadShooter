#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>

namespace
{
    constexpr int   numPeakBins  = 1024;
    constexpr float chokeFadeMs  = 4.0f;
    constexpr float envFloor     = 0.001f;   // -60 dB

    inline float hermite (float xm1, float x0, float x1, float x2, float t)
    {
        const float c0 = x0;
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    inline float decayCoeff (double timeMs, double sampleRate)
    {
        const double n = juce::jmax (1.0, timeMs * 0.001 * sampleRate);
        return (float) std::exp (std::log ((double) envFloor) / n);
    }

    // Soft-Clip mit Knie ab 0.5, naehert sich 1.0 an (wie One Shooter)
    inline float softClip (float x)
    {
        const float a = std::abs (x);
        if (a <= 0.5f)
            return x;
        const float y = 0.5f + 0.5f * std::tanh ((a - 0.5f) * 2.0f);
        return std::copysign (y, x);
    }

    inline float hardClip (float x) { return juce::jlimit (-1.0f, 1.0f, x); }

    inline float levelToGain (float db) { return db <= -59.9f ? 0.0f : juce::Decibels::decibelsToGain (db); }
}

QuadShooterProcessor::QuadShooterProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    formatManager.registerBasicFormats();

    for (int s = 0; s < numSlots; ++s)
    {
        pLevel[s] = apvts.getRawParameterValue (ParamIDs::level (s));
        pTune[s]  = apvts.getRawParameterValue (ParamIDs::tune (s));
        pStart[s] = apvts.getRawParameterValue (ParamIDs::start (s));
        pEnd[s]   = apvts.getRawParameterValue (ParamIDs::end (s));
        pPan[s]   = apvts.getRawParameterValue (ParamIDs::pan (s));
        pMute[s]  = apvts.getRawParameterValue (ParamIDs::mute (s));
        pHold[s]  = apvts.getRawParameterValue (ParamIDs::hold (s));
        pDecay[s] = apvts.getRawParameterValue (ParamIDs::decay (s));
        pTone[s]  = apvts.getRawParameterValue (ParamIDs::tone (s));
        pLowCut[s]  = apvts.getRawParameterValue (ParamIDs::lowCut (s));
        pHighCut[s] = apvts.getRawParameterValue (ParamIDs::highCut (s));
        pVel[s]   = apvts.getRawParameterValue (ParamIDs::vel (s));
        pNudge[s] = apvts.getRawParameterValue (ParamIDs::nudge (s));
        rootOverride[(size_t) s] = rootAuto;
        effectiveRoot[(size_t) s] = noPitch;
        playPos[(size_t) s] = -1.0f;
    }

    auto get = [this] (const char* id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; };
    pX = get (ParamIDs::xyX);              pY = get (ParamIDs::xyY);
    pKeySync = get (ParamIDs::keySync);    pSyncMode = get (ParamIDs::syncMode);
    pLead = get (ParamIDs::lead);          pChromatic = get (ParamIDs::chromatic);
    pKeyLock = get (ParamIDs::keyLock);
    pAttack = get (ParamIDs::attack);      pRelease = get (ParamIDs::release);
    pAmpDecay = get (ParamIDs::ampDecay);
    pClipOn = get (ParamIDs::clipOn);      pClipHard = get (ParamIDs::clipHard);
    pClipDrive = get (ParamIDs::clipDrive);
    pGain = get (ParamIDs::gain);
    pDlyOn = get (ParamIDs::dlyOn);        pDlyPing = get (ParamIDs::dlyPing);
    pDlySync = get (ParamIDs::dlySync);    pDlyNote = get (ParamIDs::dlyNote);
    pDlyMs = get (ParamIDs::dlyMs);        pDlyFb = get (ParamIDs::dlyFb);
    pDlyMix = get (ParamIDs::dlyMix);
    pRevOn = get (ParamIDs::revOn);        pRevSize = get (ParamIDs::revSize);
    pRevDamp = get (ParamIDs::revDamp);    pRevMix = get (ParamIDs::revMix);
    pFxOrder = get (ParamIDs::fxOrder);    pLimiter = get (ParamIDs::limiter);
    pClipAuto = get (ParamIDs::clipAuto);
}

juce::AudioProcessorValueTreeState::ParameterLayout QuadShooterProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = [] (float v, int) { return String (v * 100.0f, 1) + " %"; };
    auto ms  = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : (v < 10.0f ? String (v, 1) : String (roundToInt (v))) + " ms"; };
    auto db  = [] (float v, int) { return String (v, 1) + " dB"; };

    auto addFloat = [&] (const String& id, const String& name, NormalisableRange<float> r, float def,
                         std::function<String (float, int)> fn)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
                        AudioParameterFloatAttributes().withStringFromValueFunction (std::move (fn))));
    };

    for (int s = 0; s < numSlots; ++s)
    {
        const auto L = slotNames[s];
        addFloat (ParamIDs::level (s), L + " Level", { -60.0f, 6.0f, 0.1f, 2.0f }, 0.0f,
                  [] (float v, int) { return v <= -59.9f ? String ("-inf") : String (v, 1) + " dB"; });
        addFloat (ParamIDs::tune (s),  L + " Pitch", { -12.0f, 12.0f, 0.001f }, 0.0f,
                  [] (float v, int) { return (v > 0.0f ? "+" : "") + String (v, 2) + " st"; });
        addFloat (ParamIDs::start (s), L + " Start", { 0.0f, 1.0f }, 0.0f, pct);
        addFloat (ParamIDs::end (s),   L + " End",   { 0.0f, 1.0f }, 1.0f, pct);
        addFloat (ParamIDs::nudge (s), L + " Time", { -maxNudgeMs, maxNudgeMs, 0.01f }, 0.0f,
                  [] (float v, int) { return std::abs (v) < 0.005f ? String ("0.0 ms") : (v > 0 ? "+" : "") + String (v, 1) + " ms"; });
        addFloat (ParamIDs::pan (s),   L + " Pan",   { -1.0f, 1.0f }, 0.0f,
                  [] (float v, int) { return std::abs (v) < 0.005f ? String ("C") : (v < 0 ? "L" : "R") + String (roundToInt (std::abs (v) * 100.0f)); });
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::mute (s), 1 }, L + " Mute", false));
        addFloat (ParamIDs::hold (s),  L + " Hold",  { 0.0f, 2000.0f, 0.0f, 0.35f }, 50.0f, ms);
        addFloat (ParamIDs::decay (s), L + " Decay", { 5.0f, 10000.0f, 0.0f, 0.3f }, 10000.0f,
                  [] (float v, int) { return v >= 9999.0f ? String ("Max") : (v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"); });
        addFloat (ParamIDs::tone (s),  L + " Tone",  { -1.0f, 1.0f }, 0.0f,
                  [] (float v, int) { return std::abs (v) < 0.005f ? String ("0") : (v > 0 ? "+" : "") + String (roundToInt (v * 100.0f)); });
        auto hz = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; };
        addFloat (ParamIDs::lowCut (s),  L + " Low Cut",  { 20.0f, 20000.0f, 0.0f, 0.25f }, 20.0f,
                  [hz] (float v, int i) { return v <= 20.5f ? String ("Off") : hz (v, i); });
        addFloat (ParamIDs::highCut (s), L + " High Cut", { 20.0f, 20000.0f, 0.0f, 0.25f }, 20000.0f,
                  [hz] (float v, int i) { return v >= 19999.0f ? String ("Off") : hz (v, i); });
        addFloat (ParamIDs::vel (s),   L + " Vel Sens", { 0.0f, 1.0f }, 0.5f, pct);
    }

    addFloat (ParamIDs::xyX, "Mix X", { 0.0f, 1.0f }, 0.5f, pct);
    addFloat (ParamIDs::xyY, "Mix Y", { 0.0f, 1.0f }, 0.5f, pct);

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ParamIDs::keySync, 1 },  "Key Sync", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::syncMode, 1 }, "Sync Mode", syncModes, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::lead, 1 },     "Lead Slot", slotNames, 0));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ParamIDs::chromatic, 1 }, "Chromatic", false));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::keyLock, 1 }, "Key Lock",
                StringArray { "Off", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));

    addFloat (ParamIDs::attack,  "Attack",  { 0.0f, 200.0f, 0.0f, 0.35f }, 0.0f, ms);
    addFloat (ParamIDs::ampDecay, "Decay",  { 5.0f, 10000.0f, 0.0f, 0.3f }, 10000.0f,
              [] (float v, int) { return v >= 9999.0f ? String ("Max") : (v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"); });
    addFloat (ParamIDs::release, "Release", { 5.0f, releaseOffValue, 0.0f, 0.35f }, releaseOffValue,
              [] (float v, int) { return v >= releaseOffValue - 0.5f ? String ("Off") : (v >= 1000.0f ? String (v / 1000.0f, 2) + " s" : String (roundToInt (v)) + " ms"); });

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::clipOn, 1 },   "Clip On",   false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::clipHard, 1 }, "Clip Hard", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::clipAuto, 1 }, "Clip Auto Gain", true));
    addFloat (ParamIDs::clipDrive, "Clip Drive", { 0.0f, 24.0f, 0.1f }, 0.0f,
              [] (float v, int) { return "+" + String (v, 1) + " dB"; });

    addFloat (ParamIDs::gain,     "Gain",     { -36.0f, 12.0f, 0.1f }, -3.0f, db);
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::limiter, 1 }, "Limiter", false));

    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ParamIDs::dlyOn, 1 },   "Delay On", false));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ParamIDs::dlyPing, 1 }, "Delay Ping-Pong", false));
    layout.add (std::make_unique<AudioParameterBool>   (ParameterID { ParamIDs::dlySync, 1 }, "Delay Sync", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::dlyNote, 1 }, "Delay Note", delayNotes, 7));
    addFloat (ParamIDs::dlyMs,  "Delay Time",     { 1.0f, 2000.0f, 0.0f, 0.4f }, 250.0f, ms);
    addFloat (ParamIDs::dlyFb,  "Delay Feedback", { 0.0f, 0.95f }, 0.35f, pct);
    addFloat (ParamIDs::dlyMix, "Delay Mix",      { 0.0f, 1.0f }, 0.3f, pct);

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::revOn, 1 }, "Reverb On", false));
    addFloat (ParamIDs::revSize, "Reverb Size", { 0.0f, 1.0f }, 0.35f,
              [] (float v, int) { return v < 0.25f ? String ("Room ") + String (roundToInt (v * 100.0f))
                                       : v < 0.6f ? String ("Hall ") + String (roundToInt (v * 100.0f))
                                                  : String ("Big ") + String (roundToInt (v * 100.0f)); });
    addFloat (ParamIDs::revDamp, "Reverb Damp", { 0.0f, 1.0f }, 0.5f, pct);
    addFloat (ParamIDs::revMix,  "Reverb Mix",  { 0.0f, 1.0f }, 0.25f, pct);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { ParamIDs::fxOrder, 1 }, "FX Order", fxOrderNames, 0));

    return layout;
}

bool QuadShooterProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void QuadShooterProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;

    gainSmoothed.reset (sampleRate, 0.02);
    gainSmoothed.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pGain->load()));

    for (int s = 0; s < numSlots; ++s)
    {
        slotGainL[s].reset (sampleRate, 0.015);
        slotGainR[s].reset (sampleRate, 0.015);
        slotGainL[s].setCurrentAndTargetValue (0.0f);
        slotGainR[s].setCurrentAndTargetValue (0.0f);
    }

    // 4x Oversampling fuer den Clipper
    const auto numCh = (size_t) juce::jmax (1, getTotalNumOutputChannels());
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        numCh, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampler->initProcessing ((size_t) samplesPerBlock);
    baseLatency = (int) std::round (oversampler->getLatencyInSamples());
    lookaheadSamples = -1;
    updateLookahead();

    clipDriveSmoothed.reset (sampleRate * 4.0, 0.02);
    clipDriveSmoothed.setCurrentAndTargetValue (1.0f);

    delayBuf.setSize (2, (int) (sampleRate * 4.5) + 8);
    delayBuf.clear();
    delayWrite = 0;
    delayTimeSmoothed.reset (sampleRate, 0.08);
    delayTimeSmoothed.setCurrentAndTargetValue ((float) (0.25 * sampleRate));
    for (auto& x : dlyLp) x = 0.0f;
    for (auto& x : dlyHp) x = 0.0f;

    reverb.setSampleRate (sampleRate);
    reverb.reset();
    limGain = 1.0f;

    for (auto& v : voices)
        v.active = false;
}

//==============================================================================
bool QuadShooterProcessor::isSupportedFile (const juce::File& file)
{
    return file.hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a;caf");
}

bool QuadShooterProcessor::loadSample (int slot, const juce::File& file)
{
    if (slot < 0 || slot >= numSlots)
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const auto maxLen = (juce::int64) (reader->sampleRate * 30.0);
    const int numSamples = (int) juce::jmin (reader->lengthInSamples, maxLen);
    const int numChannels = (int) juce::jlimit (1u, 2u, reader->numChannels);

    auto data = std::make_unique<SampleData>();
    data->buffer.setSize (numChannels, numSamples);
    reader->read (&data->buffer, 0, numSamples, 0, true, numChannels > 1);
    data->sampleRate = reader->sampleRate;
    data->name = file.getFileNameWithoutExtension();

    WaveformPeaks newPeaks;
    newPeaks.mins.resize (numPeakBins);
    newPeaks.maxs.resize (numPeakBins);
    newPeaks.numSourceSamples = numSamples;
    newPeaks.sampleRate = reader->sampleRate;
    newPeaks.name = data->name;
    for (int b = 0; b < numPeakBins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * numSamples / numPeakBins);
        const int s1 = juce::jmin (numSamples, juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * numSamples / numPeakBins)));
        float mn = 0.0f, mx = 0.0f;
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto r = data->buffer.findMinMax (ch, s0, s1 - s0);
            mn = juce::jmin (mn, r.getStart());
            mx = juce::jmax (mx, r.getEnd());
        }
        newPeaks.mins[(size_t) b] = mn;
        newPeaks.maxs[(size_t) b] = mx;
    }

    // Grundton: zuerst die Tonart im Dateinamen (z.B. "Chord_Hit_Dm", "Kick_F"), sonst aus dem Klang
    PitchResult pitch;
    const int nameRoot = SampleAnalysis::rootFromFileName (file.getFileNameWithoutExtension());
    const bool fromName = nameRoot >= 0;
    if (fromName)
    {
        pitch.tonal = true;
        pitch.midi = (float) nameRoot;
        pitch.confidence = 1.0f;
    }
    else
        pitch = PitchDetector::detect (data->buffer, data->sampleRate);

    std::unique_ptr<SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (samples[slot]);
        samples[slot] = std::move (data);
        previewFollow = false;   // Sample ist jetzt im Slot, kein doppeltes Vorhoeren
        for (auto& v : voices)
            v.layers[slot].active = false;
    }
    old.reset();

    {
        const juce::ScopedLock sl (infoLock);
        peaks[slot] = std::move (newPeaks);
        files[slot] = file;
        detected[slot] = pitch;
        rootFromName[slot] = fromName;
    }
    updateEffectiveRoot (slot);

    sendChangeMessage();
    return true;
}

bool QuadShooterProcessor::previewFile (const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;
    const int numSamples = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 10.0));
    const int numChannels = (int) juce::jlimit (1u, 2u, reader->numChannels);
    auto data = std::make_unique<SampleData>();
    data->buffer.setSize (numChannels, numSamples);
    reader->read (&data->buffer, 0, numSamples, 0, true, numChannels > 1);
    data->sampleRate = reader->sampleRate;

    // Grundton wie beim Laden in einen Slot: Dateiname zuerst, sonst aus dem Klang
    float root = noPitch;
    const int nameRoot = SampleAnalysis::rootFromFileName (file.getFileNameWithoutExtension());
    if (nameRoot >= 0)
        root = (float) nameRoot;
    else
    {
        const auto pitch = PitchDetector::detect (data->buffer, data->sampleRate);
        if (pitch.tonal)
            root = pitch.midi;
    }
    previewRoot = root;

    std::unique_ptr<SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (previewSample);
        previewSample = std::move (data);
        previewActive = false;
        previewRatio = 1.0;
    }
    previewFollow = true;
    // Laeuft eine Chromatic-Sequenz, spielt die Melodie das Sample ab: kein Extra-Klick in Originalhoehe
    previewStart = ! (hostPlaying.load() && isChromatic());
    return true;
}

// Vorhoer-Sample auf die Tonhoehe bringen, die die Lead-Zelle bei dieser Taste hat
void QuadShooterProcessor::startPreviewVoice (int note)
{
    if (previewSample == nullptr)
        return;
    const int lead = juce::jlimit (0, numSlots - 1, (int) std::round (pLead->load()));
    const float rLead = effectiveRoot[(size_t) lead].load();
    const float rPrev = previewRoot.load();

    float diff = 0.0f;
    if (rLead > noPitch + 1.0f && rPrev > noPitch + 1.0f)
    {
        diff = rLead - rPrev;
        diff -= 12.0f * std::round (diff / 12.0f);   // naechste Oktave
    }
    const float semis = (float) (note - rootNote) + pTune[lead]->load() + diff;
    previewRatio = std::exp2 ((double) semis / 12.0);
    previewPos = 0.0;
    previewActive = true;
}

void QuadShooterProcessor::renderPreview (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (! previewActive || previewSample == nullptr)
        return;
    const auto& pb = previewSample->buffer;
    const int n = pb.getNumSamples();
    const double inc = previewSample->sampleRate / currentSampleRate * previewRatio;
    const int chs = pb.getNumChannels();
    for (int i = startSample; i < startSample + numSamples; ++i)
    {
        const int k = (int) previewPos;
        if (k + 1 >= n) { previewActive = false; break; }
        const float t = (float) (previewPos - k);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            const int sc = juce::jmin (ch, chs - 1);
            const float a = pb.getSample (sc, k), b2 = pb.getSample (sc, k + 1);
            buffer.addSample (ch, i, 0.8f * (a + t * (b2 - a)));
        }
        previewPos += inc;
    }
}

void QuadShooterProcessor::clearSlot (int slot)
{
    if (slot < 0 || slot >= numSlots)
        return;
    std::unique_ptr<SampleData> old;
    {
        const juce::SpinLock::ScopedLockType sl (sampleLock);
        old = std::move (samples[slot]);
        for (auto& v : voices)
            v.layers[slot].active = false;
    }
    {
        const juce::ScopedLock sl (infoLock);
        peaks[slot] = {};
        files[slot] = juce::File();
        detected[slot] = {};
        rootFromName[slot] = false;
    }
    updateEffectiveRoot (slot);
    sendChangeMessage();
}

WaveformPeaks QuadShooterProcessor::getPeaks (int slot) const
{
    const juce::ScopedLock sl (infoLock);
    return peaks[slot];
}

juce::File QuadShooterProcessor::getSlotFile (int slot) const
{
    const juce::ScopedLock sl (infoLock);
    return files[slot];
}

PitchResult QuadShooterProcessor::getDetectedPitch (int slot) const
{
    const juce::ScopedLock sl (infoLock);
    return detected[slot];
}

void QuadShooterProcessor::setRootOverride (int slot, int midiOrMode)
{
    rootOverride[(size_t) slot] = midiOrMode;
    updateEffectiveRoot (slot);
    sendChangeMessage();
}

void QuadShooterProcessor::updateEffectiveRoot (int slot)
{
    const int ov = rootOverride[(size_t) slot].load();
    float root = noPitch;
    if (ov >= 0)
        root = (float) ov;
    else if (ov == rootAuto)
    {
        const auto p = getDetectedPitch (slot);
        if (p.tonal && ! getSlotFile (slot).getFullPathName().isEmpty())
            root = p.midi;
    }
    effectiveRoot[(size_t) slot] = root;
}

bool QuadShooterProcessor::isKeyLockActive() const
{
    return pKeyLock->load() > 0.5f && pChromatic->load() < 0.5f;
}

float QuadShooterProcessor::getSyncOffset (int slot) const
{
    if (isKeyLockActive())
    {
        // Key Lock: jeden tonalen Slot auf die Zieltonart, naechste Oktave
        const float r = effectiveRoot[(size_t) slot].load();
        if (r <= noPitch + 1.0f)
            return 0.0f;
        float diff = (float) ((int) std::round (pKeyLock->load()) - 1) - std::fmod (r, 12.0f);
        diff -= 12.0f * std::floor ((diff + 6.0f) / 12.0f);
        return diff;
    }
    if (pKeySync->load() < 0.5f)
        return 0.0f;
    const int lead = juce::jlimit (0, numSlots - 1, (int) std::round (pLead->load()));
    if (slot == lead)
        return 0.0f;
    const float rLead = effectiveRoot[(size_t) lead].load();
    const float rSlot = effectiveRoot[(size_t) slot].load();
    if (rLead <= noPitch + 1.0f || rSlot <= noPitch + 1.0f)
        return 0.0f;

    float diff = rLead - rSlot;
    if ((int) std::round (pSyncMode->load()) == 0)   // Nearest: auf naechste Oktave falten
        diff -= 12.0f * std::round (diff / 12.0f);
    return diff;
}

//==============================================================================
void QuadShooterProcessor::startVoice (int note, int midiVelocity, int soloSlot)
{
    const float chokeStep = 1.0f / (float) juce::jmax (1.0, currentSampleRate * chokeFadeMs / 1000.0);
    const bool chromatic = pChromatic->load() > 0.5f;

    // Ohne Chromatic: monofon wie One Shooter (neuer Hit choked den alten).
    // Mit Chromatic: polyfon, nur dieselbe Taste wird gechoked.
    Voice* target = nullptr;
    for (auto& v : voices)
    {
        if (v.active && (! chromatic || v.note == note || soloSlot >= 0 || v.soloSlot >= 0))
            v.fadeStep = juce::jmax (v.fadeStep, chokeStep);
        else if (! v.active && target == nullptr)
            target = &v;
    }
    if (target == nullptr)
    {
        target = &voices[0];
        for (auto& v : voices)
            if (v.age < target->age)
                target = &v;
    }

    const float vel = (float) midiVelocity / 127.0f;

    auto& v = *target;
    v = Voice();
    v.active = true;
    v.note = note;
    v.soloSlot = soloSlot;
    v.age = ++voiceCounter;
    v.noteOffset = (chromatic && note >= 0) ? (float) (note - rootNote) : 0.0f;

    bool any = false;
    for (int s = 0; s < numSlots; ++s)
    {
        const auto* d = renderSamples[s];
        if (d == nullptr || (soloSlot >= 0 && s != soloSlot))
            continue;
        const int n = d->buffer.getNumSamples();
        const double st = (double) pStart[s]->load() * (n - 1);
        const double en = juce::jmax (st + 16.0, (double) pEnd[s]->load() * (n - 1));
        auto& L = v.layers[s];
        L = Layer();
        L.active = true;
        L.position = st;
        L.endPosition = juce::jmin ((double) n - 1.0, en);
        L.baseIncrement = d->sampleRate / currentSampleRate;
        const float sens = pVel[s]->load();
        L.velGain = (1.0f - sens) + sens * vel * vel;
        // TIME: frueher/spaeter. Frueher geht nur ueber die Vorlaufzeit (Lookahead, als Latenz gemeldet)
        const int nudge = (int) std::round (pNudge[s]->load() * 0.001 * currentSampleRate);
        L.wait = soloSlot >= 0 ? 0 : juce::jmax (0, lookaheadSamples + nudge);
        any = true;
    }
    if (! any)
        v.active = false;
}

void QuadShooterProcessor::releaseVoices (int note)
{
    const float rel = pRelease->load();
    if (rel >= releaseOffValue - 0.5f)
        return;   // One-Shot

    const float coeff = decayCoeff (rel, currentSampleRate);
    for (auto& v : voices)
        if (v.active && v.note == note && ! v.releasing)
        {
            v.releasing = true;
            v.releaseCoeff = coeff;
        }
}

QuadShooterProcessor::Svf QuadShooterProcessor::makeSvf (float fc, double sr)
{
    Svf f;
    f.on = true;
    const float g = std::tan (juce::MathConstants<float>::pi * juce::jlimit (10.0f, (float) (sr * 0.45), fc) / (float) sr);
    f.k = 1.41421f;   // Q 0.707
    f.a1 = 1.0f / (1.0f + g * (g + f.k));
    f.a2 = g * f.a1;
    f.a3 = g * f.a2;
    return f;
}

void QuadShooterProcessor::renderVoices (juce::AudioBuffer<float>& out, int startSample, int numSamples)
{
    const int outChannels = out.getNumChannels();
    const double sr = currentSampleRate;
    const double attackSamples = pAttack->load() * 0.001 * sr;
    const float  ampDecayCoeff = pAmpDecay->load() >= 9999.0f ? 1.0f : decayCoeff (pAmpDecay->load(), sr);
    const double endFade = sr * 0.002;

    // Pro Slot einmal pro Block
    SlotDsp dsp[numSlots];
    for (int s = 0; s < numSlots; ++s)
    {
        auto& D = dsp[s];
        D.pitchRatio = std::exp2 ((pTune[s]->load() + getSyncOffset (s)) / 12.0);
        D.holdSamples = pHold[s]->load() * 0.001 * sr;
        D.decayCoeff = pDecay[s]->load() >= 9999.0f ? 1.0f : decayCoeff (pDecay[s]->load(), sr);
        const float tone = pTone[s]->load();
        D.toneOn = std::abs (tone) > 0.005f;
        D.toneCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 900.0f / (float) sr);
        D.toneLow  = 1.0f - 0.8f * tone;
        D.toneHigh = 1.0f + 0.8f * tone;
        if (pLowCut[s]->load() > 20.5f)     D.hp = makeSvf (pLowCut[s]->load(), sr);
        if (pHighCut[s]->load() < 19999.0f) D.lp = makeSvf (pHighCut[s]->load(), sr);
    }

    auto svf = [] (const Svf& f, float x, float& ic1, float& ic2, bool high)
    {
        const float v3 = x - ic2;
        const float v1 = f.a1 * ic1 + f.a2 * v3;
        const float v2 = ic2 + f.a2 * ic1 + f.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return high ? x - f.k * v1 - v2 : v2;
    };

    for (int i = 0; i < numSamples; ++i)
    {
        float gl[numSlots], gr[numSlots];
        for (int s = 0; s < numSlots; ++s)
        {
            gl[s] = slotGainL[s].getNextValue();
            gr[s] = slotGainR[s].getNextValue();
        }

        float outL = 0.0f, outR = 0.0f;

        for (auto& v : voices)
        {
            if (! v.active)
                continue;

            const bool inAttack = attackSamples >= 1.0 && v.attackSamples < attackSamples;
            const float att = inAttack ? (float) (v.attackSamples / attackSamples) : 1.0f;
            v.attackSamples += 1.0;
            if (! inAttack)
                v.ampDecayLevel *= ampDecayCoeff;

            float vl = 0.0f, vr = 0.0f;
            bool anyLayer = false;
            const double noteRatio = std::abs (v.noteOffset) > 0.0001f ? std::exp2 ((double) v.noteOffset / 12.0) : 1.0;

            for (int s = 0; s < numSlots; ++s)
            {
                auto& L = v.layers[s];
                if (! L.active)
                    continue;
                const auto* d = renderSamples[s];
                if (d == nullptr) { L.active = false; continue; }
                if (L.wait > 0) { --L.wait; anyLayer = true; continue; }
                const auto& D = dsp[s];

                // Hold / Decay pro Slot
                if (L.envStage == 0)
                {
                    if (L.envSamples >= D.holdSamples) L.envStage = 1;
                }
                else
                    L.envLevel *= D.decayCoeff;
                L.envSamples += 1.0;

                const int n = d->buffer.getNumSamples();
                const int idx = (int) L.position;
                const float frac = (float) (L.position - idx);
                const float* c0 = d->buffer.getReadPointer (0);
                const float* c1 = d->buffer.getReadPointer (d->buffer.getNumChannels() > 1 ? 1 : 0);
                auto at = [n] (const float* c, int k) { return c[juce::jlimit (0, n - 1, k)]; };

                const double inc = L.baseIncrement * D.pitchRatio * noteRatio;
                const float endGain = (float) juce::jlimit (0.0, 1.0, ((L.endPosition - L.position) / inc) / endFade);
                const float g = endGain * L.envLevel * L.velGain;

                float x[2];
                x[0] = hermite (at (c0, idx - 1), at (c0, idx), at (c0, idx + 1), at (c0, idx + 2), frac) * g;
                x[1] = c1 == c0 ? x[0]
                     : hermite (at (c1, idx - 1), at (c1, idx), at (c1, idx + 1), at (c1, idx + 2), frac) * g;

                for (int ch = 0; ch < 2; ++ch)
                {
                    if (D.toneOn)
                    {
                        L.toneLp[ch] += D.toneCoeff * (x[ch] - L.toneLp[ch]);
                        x[ch] = L.toneLp[ch] * D.toneLow + (x[ch] - L.toneLp[ch]) * D.toneHigh;
                    }
                    if (D.hp.on) x[ch] = svf (D.hp, x[ch], L.hp1[ch], L.hp2[ch], true);
                    if (D.lp.on) x[ch] = svf (D.lp, x[ch], L.lp1[ch], L.lp2[ch], false);
                }

                if (v.soloSlot >= 0) { vl += x[0]; vr += x[1]; }
                else                 { vl += x[0] * gl[s]; vr += x[1] * gr[s]; }

                L.position += inc;
                if (L.position >= L.endPosition || (L.envStage == 1 && L.envLevel <= envFloor))
                    L.active = false;
                else
                    anyLayer = true;
            }

            const float amp = att * v.ampDecayLevel * v.fadeGain * v.releaseGain;
            outL += vl * amp;
            outR += vr * amp;

            if (v.releasing)       v.releaseGain *= v.releaseCoeff;
            if (v.fadeStep > 0.0f) v.fadeGain -= v.fadeStep;

            if (! anyLayer || v.fadeGain <= 0.0f || v.releaseGain <= envFloor || v.ampDecayLevel <= envFloor)
                v.active = false;
        }

        if (outChannels == 1)
            out.addSample (0, startSample + i, 0.5f * (outL + outR));
        else
        {
            out.addSample (0, startSample + i, outL);
            out.addSample (1, startSample + i, outR);
        }
    }
}

void QuadShooterProcessor::processClipper (juce::AudioBuffer<float>& buffer)
{
    const bool on = pClipOn->load() > 0.5f;
    const bool hard = pClipHard->load() > 0.5f;
    const bool autoGain = pClipAuto->load() > 0.5f;
    clipDriveSmoothed.setTargetValue (on ? juce::Decibels::decibelsToGain (pClipDrive->load()) : 1.0f);

    // Pegel vor dem Clipper (fuer Auto Gain)
    double inSum = 0.0;
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            inSum += (double) buffer.getSample (ch, i) * buffer.getSample (ch, i);

    juce::dsp::AudioBlock<float> block (buffer);
    auto up = oversampler->processSamplesUp (block);

    float maxReduction = 0.0f;
    const auto numCh = up.getNumChannels();
    const auto numS  = up.getNumSamples();

    for (size_t i = 0; i < numS; ++i)
    {
        const float drive = clipDriveSmoothed.getNextValue();
        for (size_t ch = 0; ch < numCh; ++ch)
        {
            const float x = up.getSample ((int) ch, (int) i) * drive;
            float y = x;
            if (on)
            {
                y = hard ? hardClip (x) : softClip (x);
                const float ax = std::abs (x), ay = std::abs (y);
                if (ax > 1e-6f && ay < ax)
                    maxReduction = juce::jmax (maxReduction, juce::Decibels::gainToDecibels (ax / juce::jmax (1e-6f, ay)));
            }
            up.setSample ((int) ch, (int) i, y);
        }
    }

    oversampler->processSamplesDown (block);

    // Auto Gain: Lautheit nach dem Clipper an die vorher angleichen (gleitend ~300 ms),
    // so hoert man nur die Saettigung, nicht einfach mehr Pegel
    {
        double outSum = 0.0;
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                outSum += (double) buffer.getSample (ch, i) * buffer.getSample (ch, i);
        const float n = (float) juce::jmax (1, buffer.getNumSamples() * buffer.getNumChannels());
        const float a = 1.0f - std::exp (-(float) buffer.getNumSamples() / (0.3f * (float) currentSampleRate));
        if (inSum / n > 1e-8)   // nur bei Signal nachfuehren
        {
            clipInPow  += a * ((float) (inSum / n)  - clipInPow);
            clipOutPow += a * ((float) (outSum / n) - clipOutPow);
        }
        const float target = (autoGain && on && clipOutPow > 1e-10f)
            ? juce::jlimit (0.06f, 2.0f, std::sqrt (clipInPow / clipOutPow)) : 1.0f;
        const float startG = clipAutoGain;
        const int numS2 = buffer.getNumSamples();
        for (int i = 0; i < numS2; ++i)
        {
            const float g = startG + (target - startG) * (float) (i + 1) / (float) numS2;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, buffer.getSample (ch, i) * g);
        }
        clipAutoGain = target;
    }

    const float prev = clipReductionDb.load();
    clipReductionDb = maxReduction > prev ? maxReduction : prev * 0.85f;
}

void QuadShooterProcessor::updateLookahead()
{
    // Vorlauf nur, wenn mindestens ein Slot frueher spielen soll; sonst keine zusaetzliche Latenz
    bool anyEarly = false;
    for (int s = 0; s < numSlots; ++s)
        anyEarly = anyEarly || pNudge[s]->load() < -0.005f;
    const int look = anyEarly ? (int) std::round (maxNudgeMs * 0.001 * currentSampleRate) : 0;
    if (look != lookaheadSamples)
    {
        lookaheadSamples = look;
        setLatencySamples (baseLatency + look);
    }
}

void QuadShooterProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    updateLookahead();
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    // Ziel-Gains pro Slot: XY-Gewicht * Level * Mute * Pan
    const auto w = xyWeights (pX->load(), pY->load());
    for (int s = 0; s < numSlots; ++s)
    {
        const float g = w[(size_t) s] * levelToGain (pLevel[s]->load()) * (pMute[s]->load() > 0.5f ? 0.0f : 1.0f);
        const float angle = (pPan[s]->load() + 1.0f) * juce::MathConstants<float>::pi * 0.25f;
        slotGainL[s].setTargetValue (g * std::cos (angle) * juce::MathConstants<float>::sqrt2);
        slotGainR[s].setTargetValue (g * std::sin (angle) * juce::MathConstants<float>::sqrt2);
    }

    {
        const juce::SpinLock::ScopedTryLockType tl (sampleLock);
        if (tl.isLocked())
        {
            for (int s = 0; s < numSlots; ++s)
                renderSamples[s] = samples[s].get();

            const int preview = previewRequest.exchange (-2);
            if (preview >= -1)
                startVoice (-1, 100, preview);

            // Library-Vorhoeren per Klick: einmal in Originalhoehe
            if (previewStart.exchange (false))
            {
                previewRatio = 1.0;
                previewPos = 0.0;
                previewActive = previewSample != nullptr;
            }

            int pos = 0;
            for (const auto meta : midi)
            {
                const auto msg = meta.getMessage();
                const int when = juce::jlimit (0, numSamples, meta.samplePosition);
                if (when > pos)
                {
                    renderVoices (buffer, pos, when - pos);
                    renderPreview (buffer, pos, when - pos);
                    pos = when;
                }
                if (msg.isNoteOn())
                {
                    startVoice (msg.getNoteNumber(), msg.getVelocity(), -1);
                    if (previewFollow.load() && isChromatic())
                        startPreviewVoice (msg.getNoteNumber());
                }
                else if (msg.isNoteOff())
                    releaseVoices (msg.getNoteNumber());
                else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                    for (auto& v : voices)
                        if (v.active)
                            v.fadeStep = 1.0f / (float) (currentSampleRate * chokeFadeMs / 1000.0);
            }
            if (pos < numSamples)
            {
                renderVoices (buffer, pos, numSamples - pos);
                renderPreview (buffer, pos, numSamples - pos);
            }

            // Playhead pro Slot (juengste Stimme)
            for (int s = 0; s < numSlots; ++s)
            {
                float newest = -1.0f;
                juce::uint32 newestAge = 0;
                if (renderSamples[s] != nullptr)
                    for (auto& v : voices)
                        if (v.active && v.layers[s].active && v.fadeStep <= 0.0f && v.age > newestAge)
                        {
                            newestAge = v.age;
                            newest = (float) (v.layers[s].position / renderSamples[s]->buffer.getNumSamples());
                        }
                playPos[(size_t) s] = newest;
            }

            for (auto& r : renderSamples)
                r = nullptr;
        }
    }

    bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            playing = pos->getIsPlaying();
            if (auto bpm = pos->getBpm())
                hostBpm = juce::jlimit (20.0, 999.0, *bpm);
        }
    hostPlaying = playing;

    // FX in gewaehlter Reihenfolge
    const int orderIdx = juce::jlimit (0, 5, (int) std::round (pFxOrder->load()));
    for (int k = 0; k < numFx; ++k)
    {
        switch (fxOrders[orderIdx][k])
        {
            case fxDelay:  processDelay (buffer); break;
            case fxReverb: processReverb (buffer); break;
            default:
                if (oversampler != nullptr && buffer.getNumChannels() <= (int) oversampler->numChannels)
                    processClipper (buffer);
                break;
        }
    }

    gainSmoothed.setTargetValue (juce::Decibels::decibelsToGain (pGain->load()));
    if (gainSmoothed.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = gainSmoothed.getNextValue();
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.setSample (ch, i, buffer.getSample (ch, i) * g);
        }
    }
    else
        buffer.applyGain (gainSmoothed.getTargetValue());

    processLimiter (buffer);

    const float peak = buffer.getMagnitude (0, numSamples);
    const float prevPeak = outputPeak.load();
    outputPeak = peak > prevPeak ? peak : prevPeak * 0.9f;
}

//==============================================================================
void QuadShooterProcessor::processDelay (juce::AudioBuffer<float>& buffer)
{
    const bool on = pDlyOn->load() > 0.5f;
    if (! on)
    {
        if (delayWasOn) { delayBuf.clear(); delayWasOn = false; }
        return;
    }
    delayWasOn = true;

    const double sr = currentSampleRate;
    const double sec = pDlySync->load() > 0.5f
        ? delayNoteQuarters ((int) std::round (pDlyNote->load())) * 60.0 / hostBpm.load()
        : pDlyMs->load() / 1000.0;
    const int maxLen = delayBuf.getNumSamples() - 4;
    delayTimeSmoothed.setTargetValue ((float) juce::jlimit (1.0, (double) maxLen, sec * sr));

    const float fb = pDlyFb->load();
    const float mix = pDlyMix->load();
    const bool ping = pDlyPing->load() > 0.5f;
    const int numCh = buffer.getNumChannels();
    const int len = delayBuf.getNumSamples();
    const float lpC = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 7000.0f / (float) sr);
    const float hpC = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 90.0f / (float) sr);

    float* dl = delayBuf.getWritePointer (0);
    float* dr = delayBuf.getWritePointer (1);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float inL = buffer.getSample (0, i);
        const float inR = numCh > 1 ? buffer.getSample (1, i) : inL;

        // Lesen mit linearer Interpolation
        const float d = delayTimeSmoothed.getNextValue();
        double rp = (double) delayWrite - d;
        while (rp < 0.0) rp += len;
        const int r0 = (int) rp;
        const int r1 = (r0 + 1) % len;
        const float t = (float) (rp - r0);
        float wl = dl[r0] + t * (dl[r1] - dl[r0]);
        float wr = dr[r0] + t * (dr[r1] - dr[r0]);

        // Feedback-Pfad etwas abdunkeln und entbassen
        float f[2] = { wl, wr };
        for (int ch = 0; ch < 2; ++ch)
        {
            dlyLp[ch] += lpC * (f[ch] - dlyLp[ch]);
            dlyHp[ch] += hpC * (dlyLp[ch] - dlyHp[ch]);
            f[ch] = dlyLp[ch] - dlyHp[ch];
        }

        if (ping)
        {
            // Mono-Eingang links, Echos springen hin und her
            dl[delayWrite] = 0.5f * (inL + inR) + f[1] * fb;
            dr[delayWrite] = f[0] * fb;
        }
        else
        {
            dl[delayWrite] = inL + f[0] * fb;
            dr[delayWrite] = inR + f[1] * fb;
        }
        delayWrite = (delayWrite + 1) % len;

        if (numCh > 1)
        {
            buffer.setSample (0, i, inL + wl * mix);
            buffer.setSample (1, i, inR + wr * mix);
        }
        else
            buffer.setSample (0, i, inL + 0.5f * (wl + wr) * mix);
    }
}

void QuadShooterProcessor::processReverb (juce::AudioBuffer<float>& buffer)
{
    const bool on = pRevOn->load() > 0.5f;
    if (! on)
    {
        if (reverbWasOn) { reverb.reset(); reverbWasOn = false; }
        return;
    }
    reverbWasOn = true;

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.3f + 0.68f * pRevSize->load();   // kleiner Raum .. grosse Halle
    rp.damping  = pRevDamp->load();
    // juce::Reverb verstaerkt intern: dry x2, wet x3. dryLevel 0.5 = Original unveraendert (0 dB)
    rp.wetLevel = pRevMix->load() * 0.6f;
    rp.dryLevel = 0.5f;
    rp.width    = 1.0f;
    reverb.setParameters (rp);

    if (buffer.getNumChannels() > 1)
        reverb.processStereo (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());
    else
        reverb.processMono (buffer.getWritePointer (0), buffer.getNumSamples());
}

void QuadShooterProcessor::processLimiter (juce::AudioBuffer<float>& buffer)
{
    if (pLimiter->load() < 0.5f)
    {
        limGain = 1.0f;
        limitReductionDb = limitReductionDb.load() * 0.85f;
        return;
    }

    // Peak-Limiter, Ceiling -1 dB: sofortiger Attack, 80 ms Release, danach harte Grenze
    const float ceiling = juce::Decibels::decibelsToGain (-1.0f);
    const float rel = std::exp (-1.0f / (0.08f * (float) currentSampleRate));
    const int numCh = buffer.getNumChannels();
    float minGain = 1.0f;

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        float peak = 0.0f;
        for (int ch = 0; ch < numCh; ++ch)
            peak = juce::jmax (peak, std::abs (buffer.getSample (ch, i)));
        const float target = peak * limGain > ceiling ? ceiling / juce::jmax (1e-9f, peak) : 1.0f;
        limGain = target < limGain ? target : target + (limGain - target) * rel;
        minGain = juce::jmin (minGain, limGain);
        for (int ch = 0; ch < numCh; ++ch)
            buffer.setSample (ch, i, juce::jlimit (-ceiling, ceiling, buffer.getSample (ch, i) * limGain));
    }

    const float red = -juce::Decibels::gainToDecibels (minGain);
    const float prev = limitReductionDb.load();
    limitReductionDb = red > prev ? red : prev * 0.85f;
}

//==============================================================================
void QuadShooterProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    for (int s = 0; s < numSlots; ++s)
    {
        state.setProperty ("path" + slotNames[s], getSlotFile (s).getFullPathName(), nullptr);
        state.setProperty ("root" + slotNames[s], rootOverride[(size_t) s].load(), nullptr);
    }
    state.setProperty ("activeSlot", activeSlot.load(), nullptr);
    state.setProperty ("showLibrary", showLibrary, nullptr);
    state.setProperty ("previewOnClick", previewOnClick, nullptr);
    for (int s = 0; s < numSlots; ++s)
        state.setProperty ("cat" + slotNames[s], slotCategory[s], nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void QuadShooterProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;
    auto state = juce::ValueTree::fromXml (*xml);
    if (! state.isValid())
        return;

    showLibrary = (bool) state.getProperty ("showLibrary", true);
    previewOnClick = (bool) state.getProperty ("previewOnClick", true);
    for (int s = 0; s < numSlots; ++s)
        slotCategory[s] = state.getProperty ("cat" + slotNames[s], {}).toString();
    activeSlot = juce::jlimit (0, numSlots - 1, (int) state.getProperty ("activeSlot", 0));
    apvts.replaceState (state);

    for (int s = 0; s < numSlots; ++s)
    {
        rootOverride[(size_t) s] = (int) state.getProperty ("root" + slotNames[s], rootAuto);
        const juce::File f (state.getProperty ("path" + slotNames[s]).toString());
        if (f.getFullPathName().isNotEmpty() && f.existsAsFile())
            loadSample (s, f);
        else
            clearSlot (s);
    }
}

juce::AudioProcessorEditor* QuadShooterProcessor::createEditor()
{
    return new QuadShooterEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new QuadShooterProcessor();
}
