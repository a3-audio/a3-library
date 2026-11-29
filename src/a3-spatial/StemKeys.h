// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "EditorStyle.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

// The event editor's row of stem keys: one key per stem in the stem's colour (its number in that
// colour when off, filled with it when on), exactly one on. The row only shows and reports: a press
// goes out through onPressed and the owner decides (a3-analysis' EventPanel, StemDeck's sheet), then
// calls setSelected. The keys share the row's width, a gap between them, as tall as the row.
// Moved out of a3-analysis' EventPanel (plan 11, Task 6.4) so both editors draw the same row.
class StemKeys : public juce::Component
{
public:
    static constexpr int count = 4;

    // The style outlives the row (its owner holds both).
    explicit StemKeys(const EditorStyle&);

    // After the owner changed the style: the keys take its colours again.
    void styleChanged();

    // The owner's call: nothing is heard. A stem outside the row changes nothing.
    void setSelected(int stem);
    int selected() const { return stem; }
    // A key pressed, with its stem; the owner applies it.
    std::function<void(int stem)> onPressed;
    // What a key press does, callable from a test.
    void press(int stem);

    // A title per stem (the host's); an empty one shows the number.
    void setTitles(std::array<juce::String, count>);
    void setKeysEnabled(bool);

    const juce::TextButton& key(int stem) const;

    void resized() override;

    // The gap between two keys, as a share of the row's height.
    static constexpr float gapShare = 0.14f;

private:
    void showKeys();

    const EditorStyle& style;
    int stem = 0;
    std::array<juce::String, count> titles;
    juce::TextButton keys[count];

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StemKeys)
};
