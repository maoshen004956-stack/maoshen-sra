// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace jam {
struct Item {
    juce::String id, name;
    juce::File file;
    bool font = false, builtIn = false;
    int bpm = 0, num = 0, den = 0;
    juce::String bank, category, tags;
};

// The constructor scans once. Serialise mutations on a worker, then pass a
// copy of the catalogue to the UI. All stored paths are sandbox-relative.
class Library {
public:
    static constexpr const char* styleExtensions = "mid;midi;sty;stl;prs;sst;fps;bcs;pcs";
    static constexpr const char* soundExtensions = "sf2;sf3";
    static bool supports(const juce::File& file) {
        return file.hasFileExtension(styleExtensions) || file.hasFileExtension(soundExtensions);
    }
    Library(juce::File resources, juce::File data);
    void scan();
    std::vector<Item> items;
    Item find(juce::String id) const;

    // A matching user title within the same category updates that entry.
    // Successful operations also update items. Built-ins are immutable.
    juce::Result importFile(juce::File source, Item& result);
    juce::Result remove(juce::String id);
    juce::Result rollback(juce::String id);
    bool canRollback(juce::String id) const;

private:
    juce::File resourcesRoot, libraryRoot;
    void publish(const Item&);
    juce::File entry(juce::String id) const;
};
} // namespace jam
