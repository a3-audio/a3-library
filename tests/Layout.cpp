// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include <gtest/gtest.h>
#include <functional>
#include "Layout.h"
#include "SpatialTestData.h"

namespace
{
const juce::File& shippedDirectory = a3test::shippedSpatialDirectory;

juce::String shippedFile (const char* name) { return shippedDirectory.getChildFile (name).loadFileAsString(); }

juce::var parseJson (const juce::String& text)
{
    return juce::JSON::parse (text);
}

juce::var shippedMainParameters() { return parseJson (shippedFile ("main.parameters.json")); }

// The shipped main decoder with one edit applied to its parsed form.
juce::String editedMainDecoder (const std::function<void (juce::DynamicObject&)>& edit)
{
    auto parsed = parseJson (shippedFile ("main.decoder.json"));
    edit (*parsed.getProperty ("Decoder", {}).getDynamicObject());
    return juce::JSON::toString (parsed);
}

juce::var parametersWith (const char* id, double value)
{
    auto parameters = shippedMainParameters().clone();
    parameters.getDynamicObject()->setProperty (id, value);
    return parameters;
}

juce::var routing (std::initializer_list<int> channels)
{
    juce::Array<juce::var> array;
    for (int channel : channels)
        array.add (channel);
    return array;
}

std::optional<a3::Layout> parseMain (const juce::String& decoder, const juce::var& parameters, juce::String& error)
{
    return a3::parseLayout (decoder, parameters, error);
}
}

TEST (Layout, TheShippedMainIsSubOnOneAndFourTops)
{
    juce::String error;
    const auto layout = parseMain (shippedFile ("main.decoder.json"), shippedMainParameters(), error);
    ASSERT_TRUE (layout.has_value()) << error;
    EXPECT_EQ (layout->subChannel, 1);
    EXPECT_EQ (layout->topChannels, (std::vector<int> { 2, 3, 4, 5 }));
    EXPECT_EQ (layout->numOutputs(), 5);
}

TEST (Layout, TheShippedBoothIsSubOnOneAndFourTops)
{
    juce::String error;
    const auto layout = parseMain (shippedFile ("booth.decoder.json"), parseJson (shippedFile ("booth.parameters.json")), error);
    ASSERT_TRUE (layout.has_value()) << error;
    EXPECT_EQ (layout->subChannel, 1);
    EXPECT_EQ (layout->topChannels, (std::vector<int> { 2, 3, 4, 5 }));
}

TEST (Layout, ARoutingGapIsAllowed)
{
    // REAPER's own booth: six tops and a gap at 7 and 8.
    const auto decoder = editedMainDecoder ([] (juce::DynamicObject& d)
    {
        auto matrix = d.getProperty ("Matrix");
        for (int extra = 0; extra < 2; ++extra)
            matrix.getArray()->add (matrix[0]);
        d.setProperty ("Matrix", matrix);
        d.setProperty ("Routing", routing ({ 2, 3, 4, 5, 6, 9 }));
    });
    juce::String error;
    const auto layout = parseMain (decoder, shippedMainParameters(), error);
    ASSERT_TRUE (layout.has_value()) << error;
    EXPECT_EQ (layout->topChannels, (std::vector<int> { 2, 3, 4, 5, 6, 9 }));
    EXPECT_EQ (layout->numOutputs(), 9);
}

TEST (Layout, DuplicateRoutingIsRefused)
{
    const auto decoder = editedMainDecoder ([] (juce::DynamicObject& d) { d.setProperty ("Routing", routing ({ 2, 3, 3, 5 })); });
    juce::String error;
    EXPECT_FALSE (parseMain (decoder, shippedMainParameters(), error).has_value());
    EXPECT_TRUE (error.contains ("twice")) << error;
}

TEST (Layout, ASubOnATopsChannelIsRefused)
{
    juce::String error;
    EXPECT_FALSE (parseMain (shippedFile ("main.decoder.json"), parametersWith ("swChannel", 3), error).has_value());
    EXPECT_TRUE (error.contains ("sub")) << error;
}

TEST (Layout, SwModeZeroMeansNoSub)
{
    juce::String error;
    const auto layout = parseMain (shippedFile ("main.decoder.json"), parametersWith ("swMode", 0), error);
    ASSERT_TRUE (layout.has_value()) << error;
    EXPECT_FALSE (layout->hasSub());
    EXPECT_EQ (layout->subChannel, 0);
    EXPECT_EQ (layout->numOutputs(), 5);
}

TEST (Layout, AnUnsupportedSubModeIsRefused)
{
    juce::String error;
    EXPECT_FALSE (parseMain (shippedFile ("main.decoder.json"), parametersWith ("swMode", 2), error).has_value());
    EXPECT_TRUE (error.contains ("swMode")) << error;
}

TEST (Layout, OrderOtherThanThreeIsRefused)
{
    const auto decoder = editedMainDecoder ([] (juce::DynamicObject& d)
    {
        juce::Array<juce::var> rows;
        for (const auto& row : *d.getProperty ("Matrix").getArray())
        {
            juce::Array<juce::var> shortRow;
            for (int i = 0; i < 9; ++i)
                shortRow.add (row[i]);
            rows.add (shortRow);
        }
        d.setProperty ("Matrix", rows);
    });
    juce::String error;
    EXPECT_FALSE (parseMain (decoder, shippedMainParameters(), error).has_value());
    EXPECT_TRUE (error.contains ("order 3")) << error;
}

// SpatialBus refuses decoders wider than 31 outputs (JUCE's preallocated channel
// table); the data rule refuses them first, so a file the loader accepts runs.
TEST (Layout, MoreOutputsThanTheEngineRunsAreRefused)
{
    const auto decoder = editedMainDecoder ([] (juce::DynamicObject& d) { d.setProperty ("Routing", routing ({ 2, 3, 4, 32 })); });
    juce::String error;
    EXPECT_FALSE (parseMain (decoder, shippedMainParameters(), error).has_value());
    EXPECT_TRUE (error.contains ("31")) << error;

    error = {};
    EXPECT_FALSE (parseMain (shippedFile ("main.decoder.json"), parametersWith ("swChannel", 32), error).has_value());
    EXPECT_TRUE (error.contains ("31")) << error;

    const auto widest = editedMainDecoder ([] (juce::DynamicObject& d) { d.setProperty ("Routing", routing ({ 2, 3, 4, 31 })); });
    EXPECT_TRUE (parseMain (widest, shippedMainParameters(), error).has_value()) << error;
}

TEST (Layout, BadJsonIsRefused)
{
    juce::String error;
    EXPECT_FALSE (parseMain ("{ not json", shippedMainParameters(), error).has_value());
    EXPECT_TRUE (error.contains ("JSON")) << error;
}

// The engine's port names of a zone: "<zone>_sub", then "<zone>_top_1".. in zoneChannels' order, as the
// Core registers them, so another program's speaker ports read like the Core's.
TEST (Layout, AZonesPortNamesAreTheEnginesOwn)
{
    a3::Layout withSub;
    withSub.subChannel = 1;
    withSub.topChannels = { 2, 3, 4, 5 };
    EXPECT_EQ (a3::zonePortNames ("main", withSub),
               (std::vector<std::string> { "main_sub", "main_top_1", "main_top_2", "main_top_3", "main_top_4" }));

    a3::Layout topsOnly;
    topsOnly.topChannels = { 3, 1 };
    EXPECT_EQ (a3::zonePortNames ("booth", topsOnly), (std::vector<std::string> { "booth_top_1", "booth_top_2" }));
}
