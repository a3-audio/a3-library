// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "StemKeys.h"

namespace
{
constexpr int radioGroup = 13;
}

StemKeys::StemKeys(const EditorStyle& editorStyle) : style(editorStyle)
{
    for (int s = 0; s < count; ++s)
    {
        keys[s].setRadioGroupId(radioGroup);
        keys[s].setClickingTogglesState(true);
        keys[s].onClick = [this, s] { press(s); };
        addAndMakeVisible(keys[s]);
    }
    styleChanged();
    showKeys();
}

void StemKeys::styleChanged()
{
    for (int s = 0; s < count; ++s)
    {
        keys[s].setColour(juce::TextButton::buttonColourId, style.background);
        keys[s].setColour(juce::TextButton::textColourOffId, style.stem(s));
        keys[s].setColour(juce::TextButton::buttonOnColourId, style.stem(s));
        keys[s].setColour(juce::TextButton::textColourOnId, style.background);
    }
    repaint();
}

void StemKeys::setSelected(int newStem)
{
    if (newStem >= 0 && newStem < count)
        stem = newStem;
    showKeys();
}

// The radio group has already lit the pressed key; the owner's setSelected decides what stays lit.
void StemKeys::press(int pressed)
{
    showKeys();
    if (onPressed)
        onPressed(pressed);
}

void StemKeys::setTitles(std::array<juce::String, count> newTitles)
{
    titles = std::move(newTitles);
    showKeys();
}

void StemKeys::setKeysEnabled(bool enabled)
{
    for (auto& k : keys)
        k.setEnabled(enabled);
}

const juce::TextButton& StemKeys::key(int s) const
{
    return keys[juce::jlimit(0, count - 1, s)];
}

void StemKeys::resized()
{
    auto row = getLocalBounds();
    const auto gap = juce::roundToInt((float)row.getHeight() * gapShare);
    const auto width = (row.getWidth() - gap * (count - 1)) / count;
    for (int s = 0; s < count; ++s)
    {
        keys[s].setBounds(row.removeFromLeft(width));
        row.removeFromLeft(gap);
    }
}

void StemKeys::showKeys()
{
    for (int s = 0; s < count; ++s)
    {
        keys[s].setButtonText(titles[(size_t)s].isNotEmpty() ? titles[(size_t)s] : juce::String(s + 1));
        keys[s].setToggleState(s == stem, juce::dontSendNotification);
    }
}
