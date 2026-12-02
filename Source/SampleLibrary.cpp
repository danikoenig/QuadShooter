#include "SampleLibrary.h"
#include <cmath>
#include <set>

namespace
{
    constexpr double maxOneShotSeconds = 3.0;
    constexpr double minOneShotSeconds = 0.02;
    const char* audioWildcard = "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.caf";
    constexpr int indexVersion = 2;
}

SampleLibrary::SampleLibrary() : juce::Thread ("Quad Shooter Library Scan")
{
    formatManager.registerBasicFormats();
    load();
    // Eintraege aus aelteren Versionen (ohne Grundton/Kategorie) im Hintergrund nachanalysieren
    if (analysePending.load() > 0)
        startWorker();
}

SampleLibrary::~SampleLibrary()
{
    stopThread (4000);
}

static juce::File appDataDir (const char* name)
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
               .getChildFile ("Application Support").getChildFile (name);
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile (name);
   #endif
}

juce::File SampleLibrary::indexFile()
{
    return appDataDir ("Quad Shooter").getChildFile ("library.json");
}

void SampleLibrary::load()
{
    auto f = indexFile();
    if (! f.existsAsFile())
        f = appDataDir ("One Shooter").getChildFile ("library.json");   // Index von One Shooter uebernehmen
    if (! f.existsAsFile())
        return;

    auto json = juce::JSON::parse (f);
    const juce::ScopedLock sl (lock);
    if (auto* arr = json.getProperty ("entries", {}).getArray())
    {
        for (auto& v : *arr)
        {
            Entry e;
            e.file = juce::File (v.getProperty ("path", {}).toString());
            e.name = e.file.getFileNameWithoutExtension();
            e.folder = v.getProperty ("folder", {}).toString();
            e.seconds = (double) v.getProperty ("seconds", 0.0);
            e.analysed = (bool) v.getProperty ("an", false);
            if (e.analysed)
            {
                e.root = (float) (double) v.getProperty ("root", (double) SampleAnalysis::noRoot);
                e.rootFromName = (bool) v.getProperty ("rn", false);
                e.category = v.getProperty ("cat", {}).toString();
            }
            if (e.file.getFullPathName().isNotEmpty())
                entries.push_back (e);
        }
    }

    if (auto* r = json.getProperty ("roots", {}).getArray())
        for (auto& v : *r)
            roots.addIfNotAlreadyThere (juce::File (v.toString()));

    // Aeltere Indexe ohne Ordnerliste: Wurzelordner aus Dateipfad und relativem Ordner ableiten
    for (auto& e : entries)
    {
        const int depth = juce::StringArray::fromTokens (e.folder, "/", "").size();
        auto dir = e.file.getParentDirectory();
        for (int i = 1; i < depth; ++i)
            dir = dir.getParentDirectory();
        if (depth > 0)
            roots.addIfNotAlreadyThere (dir);
    }

    int missing = 0;
    for (auto& e : entries)
        if (! e.analysed) ++missing;
    analysePending = missing;
}

void SampleLibrary::save() const
{
    juce::Array<juce::var> arr, rootArr;
    {
        const juce::ScopedLock sl (lock);
        for (auto& e : entries)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("path", e.file.getFullPathName());
            o->setProperty ("folder", e.folder);
            o->setProperty ("seconds", e.seconds);
            if (e.analysed)
            {
                o->setProperty ("an", true);
                o->setProperty ("root", (double) e.root);
                o->setProperty ("rn", e.rootFromName);
                o->setProperty ("cat", e.category);
            }
            arr.add (juce::var (o));
        }
        for (auto& r : roots)
            rootArr.add (r.getFullPathName());
    }

    auto* root = new juce::DynamicObject();
    root->setProperty ("version", indexVersion);
    root->setProperty ("roots", rootArr);
    root->setProperty ("entries", arr);

    auto f = indexFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText (juce::JSON::toString (juce::var (root), false));
}

void SampleLibrary::startWorker()
{
    bool needsStart = false;
    {
        const juce::ScopedLock sl (lock);
        needsStart = ! scannerBusy;
        scannerBusy = true;
    }
    if (needsStart)
    {
        stopThread (4000);   // falls der alte Thread gerade endet
        startThread (juce::Thread::Priority::low);
    }
    sendChangeMessage();
}

void SampleLibrary::addFolder (const juce::File& folder)
{
    if (! folder.isDirectory())
        return;
    {
        const juce::ScopedLock sl (lock);
        pendingFolders.addIfNotAlreadyThere (folder);
        roots.addIfNotAlreadyThere (folder);
        if (! scannerBusy) { filesChecked = 0; oneShotsFound = 0; }
    }
    startWorker();
}

juce::File SampleLibrary::rootForName (const juce::String& rootName) const
{
    const juce::ScopedLock sl (lock);
    for (auto& r : roots)
        if (r.getFileName() == rootName)
            return r;
    return {};
}

void SampleLibrary::rescanAll()
{
    juce::Array<juce::File> all;
    {
        const juce::ScopedLock sl (lock);
        all = roots;
        // Analyse neu erzwingen
        for (auto& e : entries) e.analysed = false;
    }
    for (auto& r : all)
    {
        if (r.isDirectory())
            addFolder (r);
        else
            removeFolder (r.getFileName());   // Ordner gibt es nicht mehr
    }
}

void SampleLibrary::rescanFolder (const juce::String& rootName)
{
    const auto r = rootForName (rootName);
    if (r.isDirectory())
    {
        {
            const juce::ScopedLock sl (lock);
            for (auto& e : entries)
                if (e.folder.upToFirstOccurrenceOf ("/", false, false) == rootName)
                    e.analysed = false;
        }
        addFolder (r);
    }
}

void SampleLibrary::removeFolder (const juce::String& rootName)
{
    {
        const juce::ScopedLock sl (lock);
        entries.erase (std::remove_if (entries.begin(), entries.end(), [&] (const Entry& e)
                       { return e.folder.upToFirstOccurrenceOf ("/", false, false) == rootName; }), entries.end());
        for (int i = roots.size(); --i >= 0;)
            if (roots[i].getFileName() == rootName)
                roots.remove (i);
    }
    save();
    sendChangeMessage();
}

void SampleLibrary::clear()
{
    signalThreadShouldExit();
    stopThread (4000);
    {
        const juce::ScopedLock sl (lock);
        entries.clear();
        roots.clear();
        pendingFolders.clear();
        scannerBusy = false;
    }
    analysePending = 0;
    save();
    sendChangeMessage();
}

std::vector<SampleLibrary::Entry> SampleLibrary::getEntries() const
{
    const juce::ScopedLock sl (lock);
    return entries;
}

juce::String SampleLibrary::getCurrentFolderName() const
{
    const juce::ScopedLock sl (lock);
    return currentFolder;
}

void SampleLibrary::run()
{
    for (;;)
    {
        // 1) Ordner scannen
        for (;;)
        {
            juce::File next;
            {
                const juce::ScopedLock sl (lock);
                if (threadShouldExit()) { scannerBusy = false; return; }
                if (pendingFolders.isEmpty()) { currentFolder = {}; break; }
                next = pendingFolders.removeAndReturn (0);
                currentFolder = next.getFileName();
            }
            scanFolder (next);
            save();
            sendChangeMessage();
        }

        // 2) Eintraege ohne Analyse nachholen (z. B. aus aelteren Versionen)
        analyseMissing();

        {
            const juce::ScopedLock sl (lock);
            if (threadShouldExit() || pendingFolders.isEmpty())
            {
                scannerBusy = false;
                break;
            }
        }
    }
    sendChangeMessage();
}

bool SampleLibrary::analyseEntry (Entry& e)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (e.file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;
    const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * maxOneShotSeconds + 1));
    const int ch = (int) juce::jlimit (1u, 2u, reader->numChannels);
    juce::AudioBuffer<float> buf (ch, n);
    if (! reader->read (&buf, 0, n, 0, true, ch > 1))
        return false;
    const auto r = SampleAnalysis::analyse (buf, reader->sampleRate, e.name);
    e.root = r.rootMidi;
    e.rootFromName = r.rootFromName;
    e.category = r.category;
    e.analysed = true;
    return true;
}

void SampleLibrary::analyseMissing()
{
    // Liste der noch nicht analysierten Dateien
    std::vector<juce::File> todo;
    {
        const juce::ScopedLock sl (lock);
        for (auto& e : entries)
            if (! e.analysed) todo.push_back (e.file);
        currentFolder = {};
    }
    analysePending = (int) todo.size();
    int sinceSave = 0;

    for (auto& f : todo)
    {
        if (threadShouldExit())
            return;
        Entry tmp;
        {
            const juce::ScopedLock sl (lock);
            auto it = std::find_if (entries.begin(), entries.end(), [&] (const Entry& e) { return e.file == f; });
            if (it == entries.end()) { --analysePending; continue; }
            tmp = *it;
        }
        const bool ok = analyseEntry (tmp);   // ohne Lock (Datei lesen)
        {
            const juce::ScopedLock sl (lock);
            auto it = std::find_if (entries.begin(), entries.end(), [&] (const Entry& e) { return e.file == f; });
            if (it != entries.end())
            {
                if (ok) *it = tmp;
                else    it->analysed = true;   // nicht lesbar: nicht endlos neu versuchen
            }
        }
        --analysePending;
        if (++sinceSave >= 40)
        {
            sinceSave = 0;
            save();
            sendChangeMessage();
        }
    }
    analysePending = 0;
    save();
}

void SampleLibrary::scanFolder (const juce::File& root)
{
    std::vector<Entry> found;
    int sinceUpdate = 0;

    for (const auto& item : juce::RangedDirectoryIterator (root, true, audioWildcard, juce::File::findFiles))
    {
        if (threadShouldExit())
            return;

        const auto file = item.getFile();
        if (file.getFileName().startsWithChar ('.'))
            continue;   // macOS ._ Dateien

        ++filesChecked;

        std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
        if (reader == nullptr)
            continue;

        double secs = 0.0;
        if (isOneShot (*reader, file.getFileName(), secs))
        {
            Entry e;
            e.file = file;
            e.name = file.getFileNameWithoutExtension();
            e.folder = file.getParentDirectory().getRelativePathFrom (root.getParentDirectory()).replace ("\\", "/");
            e.seconds = secs;
            reader.reset();
            analyseEntry (e);   // Grundton + Kategorie direkt beim Scannen
            found.push_back (e);
            ++oneShotsFound;
        }

        if (++sinceUpdate >= 50)
        {
            sinceUpdate = 0;
            sendChangeMessage();
        }
    }

    // In den Index uebernehmen: Eintraege dieses Ordners ersetzen (verschwundene Dateien fliegen raus)
    const juce::ScopedLock sl (lock);
    const auto rootName = root.getFileName();
    std::set<juce::String> foundPaths;
    for (auto& f : found) foundPaths.insert (f.file.getFullPathName());
    entries.erase (std::remove_if (entries.begin(), entries.end(), [&] (const Entry& e)
                   {
                       return e.file.isAChildOf (root) && foundPaths.count (e.file.getFullPathName()) == 0;
                   }), entries.end());
    for (auto& f : found)
    {
        auto it = std::find_if (entries.begin(), entries.end(), [&] (const Entry& e) { return e.file == f.file; });
        if (it != entries.end()) *it = f;
        else                     entries.push_back (f);
    }
    std::sort (entries.begin(), entries.end(), [] (const Entry& a, const Entry& b)
    {
        const int c = a.folder.compareIgnoreCase (b.folder);
        return c != 0 ? c < 0 : a.file.getFullPathName().compareNatural (b.file.getFullPathName()) < 0;
    });
    juce::ignoreUnused (rootName);
}

bool SampleLibrary::isOneShot (juce::AudioFormatReader& reader, const juce::String& fileName, double& secondsOut)
{
    if (reader.sampleRate <= 0.0 || reader.lengthInSamples <= 0)
        return false;

    secondsOut = (double) reader.lengthInSamples / reader.sampleRate;
    if (secondsOut > maxOneShotSeconds || secondsOut < minOneShotSeconds)
        return false;

    // Dateiname: Loops ausschliessen
    const auto lower = fileName.toLowerCase();
    if (lower.contains ("loop") || lower.contains ("bpm"))
        return false;

    // Metadaten: Loop-Punkte oder ACID-Loop
    const auto& md = reader.metadataValues;
    if (md.getValue ("NumSampleLoops", "0").getIntValue() > 0)
        return false;
    if (md.containsKey (juce::WavAudioFormat::acidOneShot))
    {
        if (md.getValue (juce::WavAudioFormat::acidOneShot, "0").getIntValue() == 1)
            return true;   // explizit als One-Shot markiert
        return false;      // ACID-Loop
    }

    // Huellkurve: Transient am Anfang, danach Abklingen
    const int n = (int) reader.lengthInSamples;
    const int ch = (int) juce::jlimit (1u, 2u, reader.numChannels);
    juce::AudioBuffer<float> buf (ch, n);
    if (! reader.read (&buf, 0, n, 0, true, ch > 1))
        return false;

    const int win = juce::jmax (16, (int) (reader.sampleRate * 0.005));   // 5 ms
    const int numWin = n / win;
    if (numWin < 3)
        return true;   // extrem kurz, aber laenger als 20 ms: Click/Hit

    std::vector<float> rms ((size_t) numWin);
    float peak = 0.0f;
    int peakIdx = 0;
    for (int w = 0; w < numWin; ++w)
    {
        float sum = 0.0f;
        for (int c = 0; c < ch; ++c)
        {
            const float r = buf.getRMSLevel (c, w * win, win);
            sum += r * r;
        }
        rms[(size_t) w] = std::sqrt (sum / (float) ch);
        if (rms[(size_t) w] > peak) { peak = rms[(size_t) w]; peakIdx = w; }
    }

    if (peak < 0.001f)
        return false;   // stumm

    // Onset: erstes Fenster ueber 10 % des Peaks, muss innerhalb von 60 ms liegen
    int onset = 0;
    while (onset < numWin && rms[(size_t) onset] < peak * 0.1f)
        ++onset;
    if (onset * 0.005 > 0.06)
        return false;

    // Peak kurz nach dem Onset (max. 250 ms, Stabs duerfen etwas anschwellen)
    if ((peakIdx - onset) * 0.005 > 0.25)
        return false;

    // Ende deutlich leiser als der Peak
    const int tailStart = numWin - juce::jmax (1, numWin / 4);
    float tail = 0.0f;
    for (int w = tailStart; w < numWin; ++w)
        tail += rms[(size_t) w];
    tail /= (float) (numWin - tailStart);

    return tail < peak * 0.45f;
}
