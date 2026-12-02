#include "LibraryPanel.h"
#include "Colours.h"
#include <map>

using namespace ShooterColours;

namespace
{
    // Importierter Wurzelordner = erstes Segment des relativen Pfads
    juce::String rootOf (const juce::String& folder)
    {
        return folder.upToFirstOccurrenceOf ("/", false, false);
    }

    void drawFolderIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        juce::Path p;
        const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
        p.startNewSubPath (x, y + h * 0.2f);
        p.lineTo (x + w * 0.38f, y + h * 0.2f);
        p.lineTo (x + w * 0.5f, y + h * 0.36f);
        p.lineTo (x + w, y + h * 0.36f);
        p.lineTo (x + w, y + h);
        p.lineTo (x, y + h);
        p.closeSubPath();
        g.setColour (c);
        g.fillPath (p);
    }
}

LibraryPanel::LibraryPanel (QuadShooterProcessor& p) : processor (p)
{
    search.setTextToShowWhenEmpty ("Search all (e.g. kick 909)", textDim);
    search.setFont (juce::FontOptions (13.0f));
    search.setColour (juce::TextEditor::backgroundColourId, inset);
    search.setColour (juce::TextEditor::outlineColourId, cardBorder);
    search.setColour (juce::TextEditor::focusedOutlineColourId, text.withAlpha (0.4f));
    search.setColour (juce::TextEditor::textColourId, text);
    search.setIndents (8, 6);
    search.onTextChange = [this] { rebuild(); };
    addAndMakeVisible (search);

    list.setRowHeight (38);
    list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
    list.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
    list.getViewport()->setScrollBarThickness (6);
    list.setWantsKeyboardFocus (true);
    addAndMakeVisible (list);

    upButton.onClick = [this] { goUp(); };
    upButton.setTooltip ("Up one folder");
    addAndMakeVisible (upButton);

    addButton.onClick = [this] { chooseFolder(); };
    clearButton.onClick = [this] { processor.getLibrary().clear(); };
    rescanButton.onClick = [this] { processor.getLibrary().rescanAll(); };
    rescanButton.setTooltip ("Rescan all folders: new files are added, missing ones removed, everything analysed again. "
                             "Right-click a folder to rescan or remove only that folder.");
    addAndMakeVisible (addButton);
    addAndMakeVisible (rescanButton);
    addAndMakeVisible (clearButton);

    previewButton.getProperties().set ("style", "labelled");
    previewButton.getProperties().set ("accent", accent.toString());
    previewButton.setToggleState (processor.previewOnClick, juce::dontSendNotification);
    previewButton.setTooltip ("On: a click plays the sample. While your DAW is playing, a click loads it into the active slot "
                              "without playing it, so your pattern plays it in time.");
    previewButton.onClick = [this] { processor.previewOnClick = previewButton.getToggleState(); };
    addAndMakeVisible (previewButton);

    juce::StringArray chipNames { "All" };
    chipNames.addArray (SampleAnalysis::categories());
    for (auto& n : chipNames)
    {
        auto* b = chips.add (new juce::TextButton (n));
        b->getProperties().set ("chip", true);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (4711);
        b->setTooltip (n == "All" ? juce::String ("Show all one-shots (filter is remembered per slot)")
                                  : "Show only " + n + " (filter is remembered per slot)");
        b->onClick = [this, n] { setCategory (n == "All" ? juce::String() : n); };
        addAndMakeVisible (b);
    }
    syncChips();

    status.setFont (juce::FontOptions (11.0f));
    status.setColour (juce::Label::textColourId, textDim);
    addAndMakeVisible (status);

    processor.getLibrary().addChangeListener (this);
    all = processor.getLibrary().getEntries();
    revealLoaded();
    rebuild();
}

LibraryPanel::~LibraryPanel()
{
    processor.getLibrary().removeChangeListener (this);
}

//==============================================================================
void LibraryPanel::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (card);
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (cardBorder);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (slot (active()));
    g.fillEllipse (14.0f, 17.0f, 7.0f, 7.0f);
    g.setColour (text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("LIBRARY", 28, 12, 120, 18, juce::Justification::centredLeft);
    g.setColour (slot (active()));
    g.drawText (juce::String::fromUTF8 ("\xe2\x86\x92 SLOT ") + slotLetter (active()), 90, 12, 80, 18,
                juce::Justification::centredLeft);
    g.setColour (textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String ((int) all.size()) + " one-shots", getWidth() - 130, 12, 116, 18,
                juce::Justification::centredRight);

    // Breadcrumb
    g.setColour (inset);
    g.fillRoundedRectangle (crumbArea.toFloat(), 6.0f);
    const bool searching = search.getText().isNotEmpty();
    const juce::String crumb = searching ? juce::String ("Search results")
                                         : (currentPath.isEmpty() ? juce::String ("All folders")
                                                                  : currentPath);
    g.setColour (searching || currentPath.isEmpty() ? textDim : text);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawText (crumb, crumbArea.withTrimmedLeft (10).withTrimmedRight (6), juce::Justification::centredLeft, true);

    if (all.empty())
    {
        auto hint = getLocalBounds().reduced (24).withTrimmedTop (120).withTrimmedBottom (70);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawFittedText ("Drop a folder with samples here.\n\nAll one-shots inside it\n(including subfolders)\nare found and indexed.\nYour files stay where they are.",
                          hint, juce::Justification::centredTop, 8);
    }
}

void LibraryPanel::resized()
{
    auto r = getLocalBounds().reduced (10);
    r.removeFromTop (28);
    search.setBounds (r.removeFromTop (30));
    r.removeFromTop (8);

    // Kategorie-Chips: 2 Reihen a 5
    chipArea = r.removeFromTop (48);
    {
        auto ca = chipArea;
        for (int row = 0; row < 2; ++row)
        {
            auto line = ca.removeFromTop (22);
            ca.removeFromTop (4);
            const int cw = (line.getWidth() - 4 * 4) / 5;
            for (int k = 0; k < 5; ++k)
            {
                const int i = row * 5 + k;
                if (i < chips.size())
                    chips[i]->setBounds (line.removeFromLeft (cw));
                line.removeFromLeft (4);
            }
        }
    }
    r.removeFromTop (8);

    auto crumb = r.removeFromTop (28);
    upButton.setBounds (crumb.removeFromLeft (28));
    crumb.removeFromLeft (6);
    crumbArea = crumb;
    r.removeFromTop (6);

    auto bottom = r.removeFromBottom (58);
    auto statusRow = bottom.removeFromBottom (24);
    previewButton.setBounds (statusRow.removeFromRight (84).reduced (0, 1));
    statusRow.removeFromRight (6);
    status.setBounds (statusRow);
    bottom.removeFromBottom (4);
    const int bw = (bottom.getWidth() - 12) / 3;
    addButton.setBounds (bottom.removeFromLeft (bw));
    bottom.removeFromLeft (6);
    rescanButton.setBounds (bottom.removeFromLeft (bw));
    bottom.removeFromLeft (6);
    clearButton.setBounds (bottom);

    r.removeFromBottom (6);
    list.setBounds (r);
}

void LibraryPanel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row < 0 || row >= (int) items.size())
        return;
    const auto& it = items[(size_t) row];

    auto r = juce::Rectangle<float> (0.0f, 1.0f, (float) w - 2.0f, (float) h - 2.0f);
    if (selected)
    {
        g.setColour (slot (active()).withAlpha (0.16f));
        g.fillRoundedRectangle (r, 6.0f);
    }
    else if (row % 2 == 0)
    {
        g.setColour (juce::Colours::white.withAlpha (0.02f));
        g.fillRoundedRectangle (r, 6.0f);
    }

    if (it.type != Item::sample)
    {
        drawFolderIcon (g, { 12.0f, (float) h * 0.5f - 7.0f, 18.0f, 14.0f },
                        it.type == Item::up ? textDim : accent2.withAlpha (0.85f));
        g.setColour (it.type == Item::up ? textDim : text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (it.label, 40, 0, w - 100, h, juce::Justification::centredLeft, true);
        if (it.type == Item::folder)
        {
            g.setColour (textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (juce::String (it.count), w - 60, 0, 40, h, juce::Justification::centredRight);
            g.drawText (">", w - 18, 0, 12, h, juce::Justification::centred);
        }
        return;
    }

    const auto& e = it.entry;
    const bool loaded = e.file == loadedFile();
    if (loaded)
    {
        g.setColour (slot (active()));
        g.fillRoundedRectangle (2.0f, 8.0f, 3.0f, (float) h - 16.0f, 1.5f);
    }
    // Kleine Punkte: in welchen Slots das Sample liegt
    for (int s = 0, dx = 0; s < numSlots; ++s)
        if (processor.getSlotFile (s) == e.file)
        {
            g.setColour (slot (s));
            g.fillEllipse ((float) (w - 88 + dx), (float) h * 0.5f - 3.0f, 5.0f, 5.0f);
            dx += 6;
        }

    g.setColour (selected || loaded ? text : text.withAlpha (0.85f));
    g.setFont (juce::FontOptions (13.0f, loaded ? juce::Font::bold : juce::Font::plain));
    const int nameW = w - 176;
    if (search.getText().isNotEmpty())
    {
        g.drawText (e.name, 12, 4, nameW, h / 2 - 2, juce::Justification::bottomLeft, true);
        g.setColour (textDim);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (e.folder, 12, h / 2 + 3, w - 76, h / 2 - 5, juce::Justification::topLeft, true);
    }
    else
    {
        g.drawText (e.name, 12, 0, nameW, h, juce::Justification::centredLeft, true);
    }

    // Kategorie und Grundton
    if (e.analysed)
    {
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        if (e.category.isNotEmpty())
        {
            auto tag = juce::Rectangle<float> ((float) (w - 164), (float) h * 0.5f - 8.0f, 40.0f, 16.0f);
            g.setColour (inset);
            g.fillRoundedRectangle (tag, 4.0f);
            g.setColour (textDim);
            g.drawText (e.category, tag, juce::Justification::centred);
        }
        if (e.hasRoot())
        {
            g.setColour (accent2);
            g.drawText (SampleAnalysis::pitchClassName (e.root), w - 120, 0, 28, h, juce::Justification::centred);
        }
    }

    g.setColour (textDim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText (juce::String (juce::roundToInt (e.seconds * 1000.0)) + " ms", w - 66, 0, 58, h,
                juce::Justification::centredRight);
}

//==============================================================================
void LibraryPanel::rebuild()
{
    items.clear();
    const auto query = search.getText().toLowerCase();
    const auto cat = category();

    if (query.isNotEmpty())
    {
        const auto terms = juce::StringArray::fromTokens (query, " ", "");
        for (auto& e : all)
        {
            const auto hay = (e.name + " " + e.folder).toLowerCase();
            bool ok = true;
            for (auto& t : terms)
                if (t.isNotEmpty() && ! hay.contains (t)) { ok = false; break; }
            if (ok && matches (e, cat))
                items.push_back ({ Item::sample, e.name, e.folder, 0, e });
        }
    }
    else
    {
        if (currentPath.isEmpty())
        {
            // Oberste Ebene: nur die importierten Ordner
            std::map<juce::String, int> roots;
            for (auto& e : all)
                if (matches (e, cat))
                    roots[rootOf (e.folder)]++;
            std::vector<std::pair<juce::String, int>> folders (roots.begin(), roots.end());
            std::sort (folders.begin(), folders.end(), [] (const auto& x, const auto& y) { return x.first.compareNatural (y.first) < 0; });
            for (auto& f : folders)
                items.push_back ({ Item::folder, f.first, f.first, f.second, {} });
        }
        else
        {
            // Im Ordner: alle Samples flach, Unterordner aufgeloest
            items.push_back ({ Item::up, "..", {}, 0, {} });
            for (auto& e : siblingsOf (currentPath))
                items.push_back ({ Item::sample, e.name, e.folder, 0, e });
        }
    }

    lastAuditioned = -1;
    suppressAudition = true;
    list.updateContent();
    list.deselectAllRows();

    const auto loaded = loadedFile();
    for (int i = 0; i < (int) items.size(); ++i)
        if (items[(size_t) i].type == Item::sample && items[(size_t) i].entry.file == loaded)
        {
            list.selectRow (i);
            lastAuditioned = i;
            break;
        }
    suppressAudition = false;

    upButton.setEnabled (currentPath.isNotEmpty() && search.getText().isEmpty());
    repaint();
}

void LibraryPanel::openFolder (const juce::String& path)
{
    currentPath = path;
    rebuild();
    list.scrollToEnsureRowIsOnscreen (0);
}

void LibraryPanel::goUp()
{
    if (search.getText().isNotEmpty() || currentPath.isEmpty())
        return;
    const auto from = currentPath;
    openFolder ({});
    for (int i = 0; i < (int) items.size(); ++i)
        if (items[(size_t) i].type == Item::folder && items[(size_t) i].path == from)
        {
            suppressAudition = true;
            list.selectRow (i);
            suppressAudition = false;
            break;
        }
}

void LibraryPanel::selectedRowsChanged (int lastRowSelected)
{
    if (suppressAudition || lastRowSelected < 0 || lastRowSelected >= (int) items.size())
        return;
    if (items[(size_t) lastRowSelected].type == Item::sample)
        audition (lastRowSelected);
}

void LibraryPanel::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (row < 0 || row >= (int) items.size())
        return;
    const auto type = items[(size_t) row].type;
    const auto path = items[(size_t) row].path;
    if (e.mods.isPopupMenu())
    {
        if (type == Item::folder)
            showFolderMenu (path);
        return;
    }
    if (type == Item::up)            goUp();
    else if (type == Item::folder)   openFolder (path);
    else if (row == lastAuditioned)  audition (row);   // nochmal abspielen
}

void LibraryPanel::returnKeyPressed (int row)
{
    if (row < 0 || row >= (int) items.size())
        return;
    const auto type = items[(size_t) row].type;
    if (type == Item::up)            goUp();
    else if (type == Item::folder)   openFolder (items[(size_t) row].path);
    else                             loadIntoActive (row);
}

void LibraryPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) items.size() && items[(size_t) row].type == Item::sample)
        loadIntoActive (row);
}

juce::var LibraryPanel::getDragSourceDescription (const juce::SparseSet<int>& rows)
{
    if (rows.size() < 1)
        return {};
    const int row = rows[0];
    if (row < 0 || row >= (int) items.size() || items[(size_t) row].type != Item::sample)
        return {};
    return "qs-sample:" + items[(size_t) row].entry.file.getFullPathName();
}

void LibraryPanel::loadIntoActive (int row)
{
    if (row < 0 || row >= (int) items.size() || items[(size_t) row].type != Item::sample)
        return;
    if (loadAndPlay (active(), items[(size_t) row].entry.file))
    {
        lastAuditioned = row;
        rebuild();
    }
}

int LibraryPanel::active() const
{
    return juce::jlimit (0, numSlots - 1, processor.activeSlot.load());
}

juce::File LibraryPanel::loadedFile() const
{
    return processor.getSlotFile (active());
}

void LibraryPanel::activeSlotChanged()
{
    syncChips();
    revealLoaded();
    rebuild();
}

bool LibraryPanel::loadAndPlay (int slotIndex, const juce::File& file)
{
    if (file != processor.getSlotFile (slotIndex))
    {
        if (! file.existsAsFile() || ! processor.loadSample (slotIndex, file))
        {
            status.setText ("File not found: " + file.getFileName(), juce::dontSendNotification);
            return false;
        }
    }
    if (processor.canPreview())
        processor.triggerPreview (slotIndex);
    return true;
}

void LibraryPanel::audition (int row)
{
    // Nur vorhoeren, nichts laden (laden per Drag auf einen Slot oder Doppelklick)
    if (row < 0 || row >= (int) items.size() || items[(size_t) row].type != Item::sample)
        return;
    const auto file = items[(size_t) row].entry.file;
    if (processor.isHostPlaying() && ! processor.isChromatic())
    {
        // DAW laeuft (ohne Chromatic): nur ins aktive Slot wechseln, das Pattern spielt es im Takt.
        // Mit Chromatic geht es unten weiter: Vorhoer-Sample spielt die Melodie der Lead-Zelle mit.
        if (loadAndPlay (active(), file))
        {
            lastAuditioned = row;
            list.repaint();
        }
        return;
    }
    if (! processor.previewOnClick)
    {
        lastAuditioned = row;
        return;
    }
    if (! file.existsAsFile() || ! processor.previewFile (file))
    {
        status.setText ("File not found: " + file.getFileName(), juce::dontSendNotification);
        return;
    }
    lastAuditioned = row;
    list.repaint();
}

std::vector<SampleLibrary::Entry> LibraryPanel::siblingsOf (const juce::String& root) const
{
    std::vector<SampleLibrary::Entry> result;
    for (auto& e : all)
        if (rootOf (e.folder) == root && matches (e, category()))
            result.push_back (e);
    std::sort (result.begin(), result.end(), [] (const auto& a, const auto& b)
    {
        const int c = a.name.compareNatural (b.name);
        return c != 0 ? c < 0 : a.folder.compareNatural (b.folder) < 0;
    });
    return result;
}

juce::String LibraryPanel::folderOfLoaded (int slotIndex) const
{
    const auto loaded = processor.getSlotFile (slotIndex);
    for (auto& e : all)
        if (e.file == loaded)
            return e.folder;
    return {};
}

void LibraryPanel::revealLoaded()
{
    const auto loaded = loadedFile();
    for (auto& e : all)
        if (e.file == loaded)
        {
            if (search.getText().isEmpty())
                currentPath = rootOf (e.folder);
            return;
        }
}

void LibraryPanel::step (int slotIndex, int delta)
{
    const auto loaded = processor.getSlotFile (slotIndex);
    if (loaded == juce::File())
        return;

    std::vector<juce::File> siblings;
    const bool inIndex = std::any_of (all.begin(), all.end(), [&] (const auto& e) { return e.file == loaded; });
    const auto folder = folderOfLoaded (slotIndex);

    if (inIndex)
    {
        // Alle One-Shots im selben importierten Ordner (flach)
        const auto cat = processor.slotCategory[slotIndex];
        for (auto& e : all)
            if (rootOf (e.folder) == rootOf (folder) && (matches (e, cat) || e.file == loaded))
                siblings.push_back (e.file);
        std::sort (siblings.begin(), siblings.end(), [] (const auto& a, const auto& b)
                   { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()) < 0; });
    }
    else
    {
        // Nicht im Index: Audiodateien im selben Ordner auf der Platte
        for (auto& f : loaded.getParentDirectory().findChildFiles (juce::File::findFiles, false,
                                                                  "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a;*.caf"))
            if (! f.getFileName().startsWithChar ('.'))
                siblings.push_back (f);
        std::sort (siblings.begin(), siblings.end(), [] (const auto& a, const auto& b)
                   { return a.getFileName().compareNatural (b.getFileName()) < 0; });
    }

    if (siblings.size() < 2)
        return;

    int idx = 0;
    for (int i = 0; i < (int) siblings.size(); ++i)
        if (siblings[(size_t) i] == loaded) { idx = i; break; }
    idx = (idx + delta + (int) siblings.size()) % (int) siblings.size();

    if (loadAndPlay (slotIndex, siblings[(size_t) idx]))
    {
        if (inIndex && search.getText().isEmpty())
            currentPath = rootOf (folder);
        rebuild();
        if (lastAuditioned >= 0)
            list.scrollToEnsureRowIsOnscreen (lastAuditioned);
    }
}

void LibraryPanel::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Add sample folder");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto dir = fc.getResult();
                              if (dir.isDirectory())
                                  processor.getLibrary().addFolder (dir);
                          });
}

void LibraryPanel::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto entries = processor.getLibrary().getEntries();
    if (entries.size() != all.size() || category().isNotEmpty())
    {
        all = std::move (entries);
        const int sel = list.getSelectedRow();
        rebuild();
        if (sel >= 0 && list.getSelectedRow() < 0 && sel < (int) items.size())
        {
            suppressAudition = true;
            list.selectRow (sel);
            suppressAudition = false;
        }
    }
    else
    {
        // Gleiche Eintraege, neue Analyse: Zeilen aktualisieren ohne Auswahl zu verlieren
        all = std::move (entries);
        std::map<juce::String, const SampleLibrary::Entry*> byPath;
        for (auto& e : all)
            byPath[e.file.getFullPathName()] = &e;
        for (auto& it : items)
            if (it.type == Item::sample)
                if (auto f = byPath.find (it.entry.file.getFullPathName()); f != byPath.end())
                    it.entry = *f->second;
        list.repaint();
    }
    refreshStatus();
}

void LibraryPanel::refreshStatus()
{
    auto& lib = processor.getLibrary();
    if (lib.isScanning() && lib.getCurrentFolderName().isEmpty() && lib.getAnalysePending() > 0)
        status.setText ("Analysing ... " + juce::String (lib.getAnalysePending()) + " left", juce::dontSendNotification);
    else if (lib.isScanning())
        status.setText ("Scanning " + lib.getCurrentFolderName() + " ... " + juce::String (lib.getFilesChecked())
                            + " files, " + juce::String (lib.getOneShotsFound()) + " one-shots",
                        juce::dontSendNotification);
    else
        status.setText (all.empty() ? juce::String ("No index yet") : juce::String (processor.isHostPlaying() ? "DAW playing: click = swap sample" : "Click = listen, drag onto a slot = load"),
                        juce::dontSendNotification);
}

//==============================================================================
juce::String LibraryPanel::category() const
{
    return processor.slotCategory[active()];
}

void LibraryPanel::setCategory (const juce::String& c)
{
    processor.slotCategory[active()] = c;
    syncChips();
    rebuild();
}

void LibraryPanel::syncChips()
{
    const auto cat = category();
    for (auto* b : chips)
    {
        b->getProperties().set ("chipColour", slot (active()).toString());
        b->setColour (juce::TextButton::textColourOnId, bgBottom);
        b->setColour (juce::TextButton::textColourOffId, textDim);
        b->repaint();
    }
    for (auto* b : chips)
        b->setToggleState ((cat.isEmpty() && b->getButtonText() == "All") || b->getButtonText() == cat,
                           juce::dontSendNotification);
}

void LibraryPanel::showFolderMenu (const juce::String& rootName)
{
    juce::PopupMenu m;
    m.addSectionHeader (rootName);
    m.addItem (1, "Rescan folder");
    m.addItem (2, "Remove from library");
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition(),
                     [this, rootName] (int r)
                     {
                         if (r == 1)      processor.getLibrary().rescanFolder (rootName);
                         else if (r == 2) processor.getLibrary().removeFolder (rootName);
                     });
}
