// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// The editor's row of stem keys (moved out of a3-analysis' EventPanel, plan 11 Task 6.4, so StemDeck's
// sheet and the panel draw the same row).
#include "StemKeys.h"

#include <gtest/gtest.h>

TEST(StemKeys, ExactlyOneIsOnAndAPressIsHeard)
{
    juce::ScopedJuceInitialiser_GUI init;
    const EditorStyle style;
    StemKeys keys(style);
    keys.setBounds(0, 0, 400, 60);
    std::vector<int> heard;
    keys.onPressed = [&heard](int stem) { heard.push_back(stem); };

    EXPECT_EQ(keys.selected(), 0);
    keys.setSelected(2);
    EXPECT_EQ(keys.selected(), 2);
    EXPECT_TRUE(heard.empty()) << "the owner's call is not heard";
    keys.press(1);
    ASSERT_EQ(heard, std::vector<int>{1});
    EXPECT_EQ(keys.selected(), 2) << "a press is the owner's to apply";
    keys.setSelected(1);
    for (int s = 0; s < StemKeys::count; ++s)
        EXPECT_EQ(keys.key(s).getToggleState(), s == 1) << "key " << s;
    keys.setSelected(7);
    EXPECT_EQ(keys.selected(), 1) << "no such stem: unchanged";
}

TEST(StemKeys, KeysShareTheRowAndTakeTheStemColours)
{
    juce::ScopedJuceInitialiser_GUI init;
    EditorStyle style;
    StemKeys keys(style);
    keys.setBounds(0, 0, 400, 63);
    for (int s = 0; s < StemKeys::count; ++s)
    {
        const auto& key = keys.key(s);
        EXPECT_EQ(key.getHeight(), 63) << "key " << s;
        EXPECT_GE(key.getWidth(), 63) << "key " << s;
        EXPECT_TRUE(keys.getLocalBounds().contains(key.getBounds()));
        if (s > 0)
            EXPECT_GT(key.getX(), keys.key(s - 1).getRight()) << "a gap between keys";
        EXPECT_EQ(key.findColour(juce::TextButton::buttonOnColourId), style.stem(s));
        EXPECT_EQ(key.getButtonText(), juce::String(s + 1));
    }
    keys.setTitles({"Drums", "", "", ""});
    EXPECT_EQ(keys.key(0).getButtonText(), "Drums");
    EXPECT_EQ(keys.key(1).getButtonText(), "2");

    style.stems[3] = juce::Colours::orange;
    keys.styleChanged();
    EXPECT_EQ(keys.key(3).findColour(juce::TextButton::buttonOnColourId), juce::Colours::orange);
}
