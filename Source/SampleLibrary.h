#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <vector>
#include "SampleAnalysis.h"

// Gemeinsamer One-Shot-Index fuer alle Plugin-Instanzen.
// Wird unter ~/Library/Application Support/Quad Shooter/library.json gespeichert.
// Ab v1.6 mit Grundton und Kategorie pro Sample (Analyse beim Scannen, alte Eintraege werden nachanalysiert).
class SampleLibrary : public juce::ChangeBroadcaster,
                      private juce::Thread
{
public:
    struct Entry
    {
        juce::File file;
        juce::String name;
        juce::String folder;     // relativer Pfad ab dem hinzugefuegten Ordner (erstes Segment = dessen Name)
        double seconds = 0.0;
        float root = SampleAnalysis::noRoot;   // roher MIDI-Wert oder noRoot
        bool rootFromName = false;
        juce::String category;
        bool analysed = false;
        bool hasRoot() const { return root > SampleAnalysis::noRoot + 1.0f; }
    };

    SampleLibrary();
    ~SampleLibrary() override;

    void addFolder (const juce::File& folder);   // scannt im Hintergrund (auch fuer Rescan)
    void rescanAll();
    void rescanFolder (const juce::String& rootName);
    void removeFolder (const juce::String& rootName);
    void clear();

    std::vector<Entry> getEntries() const;
    bool isScanning() const                 { const juce::ScopedLock sl (lock); return scannerBusy; }
    int  getFilesChecked() const            { return filesChecked.load(); }
    int  getOneShotsFound() const           { return oneShotsFound.load(); }
    int  getAnalysePending() const          { return analysePending.load(); }
    juce::String getCurrentFolderName() const;

    // One-Shot-Erkennung (auch fuer Tests oeffentlich)
    static bool isOneShot (juce::AudioFormatReader& reader, const juce::String& fileName, double& secondsOut);

private:
    void run() override;
    void scanFolder (const juce::File& root);
    void analyseMissing();
    bool analyseEntry (Entry& e);
    void startWorker();
    juce::File rootForName (const juce::String& rootName) const;
    void load();
    void save() const;
    static juce::File indexFile();

    juce::AudioFormatManager formatManager;

    mutable juce::CriticalSection lock;
    std::vector<Entry> entries;
    juce::Array<juce::File> roots;            // hinzugefuegte Ordner
    juce::Array<juce::File> pendingFolders;
    juce::String currentFolder;
    bool scannerBusy = false;

    std::atomic<int> filesChecked { 0 }, oneShotsFound { 0 }, analysePending { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleLibrary)
};
