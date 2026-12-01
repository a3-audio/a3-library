// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// A loudspeaker zone read as a3-core stores it: <zone>.decoder.json (IEM's AllRADecoder output, verbatim)
// and <zone>.parameters.json (SimpleDecoder {id: value}) in one variant directory.
#include <gtest/gtest.h>
#include "SpatialTestData.h"
#include "ZoneFiles.h"

namespace
{
using a3test::ScratchDirectory;

std::optional<a3::ZoneDesign> load (const juce::File& directory, const char* zone, juce::String& error)
{
    return a3::loadZone (directory, zone, error);
}
}

TEST (ZoneFiles, TheShippedMainIsSubOnOneAndFourTops)
{
    juce::String error;
    const auto zone = load (a3test::shippedSpatialDirectory, "main", error);
    ASSERT_TRUE (zone.has_value()) << error;
    EXPECT_EQ (zone->layout.subChannel, 1);
    EXPECT_EQ (zone->layout.topChannels, (std::vector<int> { 2, 3, 4, 5 }));
    EXPECT_EQ (zone->layout.decoderJson, a3test::shippedSpatialDirectory.getChildFile ("main.decoder.json").loadFileAsString());
}

TEST (ZoneFiles, TheSixPointOneBoothHasItsSixTops)
{
    juce::String error;
    const auto zone = load (a3test::booth61SpatialDirectory, "booth", error);
    ASSERT_TRUE (zone.has_value()) << error;
    EXPECT_EQ (zone->layout.subChannel, 1);
    EXPECT_EQ (zone->layout.topChannels, (std::vector<int> { 2, 3, 4, 5, 6, 9 }));
    EXPECT_EQ (zone->layout.numOutputs(), 9);
}

// The file keeps the template's "auto" (0); a zone decodes the bus at 3rd order, whatever the file says.
TEST (ZoneFiles, TheOrderIsSetToThreeExplicitly)
{
    const auto file = a3test::shippedSpatialDirectory.getChildFile ("main.parameters.json");
    ASSERT_EQ (juce::JSON::parse (file.loadFileAsString()).getProperty ("inputOrderSetting", {}), juce::var (0.0));
    juce::String error;
    const auto zone = load (a3test::shippedSpatialDirectory, "main", error);
    ASSERT_TRUE (zone.has_value()) << error;
    EXPECT_EQ ((float) (double) zone->parameters.getProperty ("inputOrderSetting", {}), a3::iemOrderThree);
    EXPECT_EQ (a3::iemOrderThree, 4.0f);
    EXPECT_EQ ((double) zone->parameters.getProperty ("highPassFrequency", {}), 150.0);   // the rest as the file has it
}

TEST (ZoneFiles, AMissingDecoderIsRefusedByName)
{
    ScratchDirectory scratch;
    ASSERT_TRUE (scratch.root().getChildFile ("main.decoder.json").deleteFile());
    juce::String error;
    EXPECT_FALSE (load (scratch.root(), "main", error).has_value());
    EXPECT_EQ (error, "main.decoder.json: file is missing in " + scratch.root().getFullPathName());
}

TEST (ZoneFiles, ParametersThatAreNoObjectAreRefusedByName)
{
    ScratchDirectory scratch;
    ASSERT_TRUE (scratch.root().getChildFile ("booth.parameters.json").replaceWithText ("[1, 2]"));
    juce::String error;
    EXPECT_FALSE (load (scratch.root(), "booth", error).has_value());
    EXPECT_EQ (error, "booth.parameters.json: expected a JSON object {id: value}");
}

TEST (ZoneFiles, ParametersThatAreNoJsonAreRefusedByName)
{
    ScratchDirectory scratch;
    ASSERT_TRUE (scratch.root().getChildFile ("main.parameters.json").replaceWithText ("{ not json"));
    juce::String error;
    EXPECT_FALSE (load (scratch.root(), "main", error).has_value());
    EXPECT_TRUE (error.startsWith ("main.parameters.json: not valid JSON")) << error;
}

// Both files are read before either is judged; the later one's refusal is the one reported (as in a3-core).
TEST (ZoneFiles, BothFilesAreReadBeforeEitherIsJudged)
{
    ScratchDirectory scratch;
    ASSERT_TRUE (scratch.root().getChildFile ("main.decoder.json").deleteFile());
    ASSERT_TRUE (scratch.root().getChildFile ("main.parameters.json").deleteFile());
    juce::String error;
    EXPECT_FALSE (load (scratch.root(), "main", error).has_value());
    EXPECT_TRUE (error.startsWith ("main.parameters.json: file is missing")) << error;
}

TEST (ZoneFiles, ALayoutTheParserRefusesNamesTheDecoderFile)
{
    ScratchDirectory scratch;
    const auto parameters = scratch.root().getChildFile ("main.parameters.json");
    ASSERT_TRUE (parameters.replaceWithText (parameters.loadFileAsString().replace ("\"swMode\": 1.0", "\"swMode\": 2.0")));
    juce::String error;
    EXPECT_FALSE (load (scratch.root(), "main", error).has_value());
    EXPECT_EQ (error, "main.decoder.json: swMode 2 is not supported: 0 (no sub) or 1 (discrete sub) only");
}

TEST (ZoneFiles, AZoneThatIsNotThereIsRefusedByName)
{
    juce::String error;
    EXPECT_FALSE (load (a3test::shippedSpatialDirectory, "lobby", error).has_value());
    EXPECT_TRUE (error.startsWith ("lobby.parameters.json: file is missing in ")) << error;
}

TEST (ConfigDirectoryReader, TextJsonAndParametersEachRefuseInTheirOwnWords)
{
    ScratchDirectory scratch;
    ASSERT_TRUE (scratch.root().getChildFile ("list.json").replaceWithText ("[1]"));
    juce::String error;
    a3::ConfigDirectoryReader reader (scratch.root(), error);

    EXPECT_FALSE (reader.readText ("absent.json").has_value());
    EXPECT_EQ (error, "absent.json: file is missing in " + scratch.root().getFullPathName());
    ASSERT_TRUE (reader.readJson ("list.json").has_value());
    EXPECT_FALSE (reader.readParameters ("list.json").has_value());
    EXPECT_EQ (error, "list.json: expected a JSON object {id: value}");
    EXPECT_FALSE (reader.fail ("x.json", "because"));
    EXPECT_EQ (error, "x.json: because");
}

TEST (ConfigDirectoryReader, WithOrderSetsOneIdOnACopy)
{
    const auto parameters = juce::JSON::parse (R"({"inputOrderSetting": 0, "weights": 2})");
    const auto ordered = a3::withOrder (parameters, "inputOrderSetting", a3::iemOrderSetting (2));
    EXPECT_EQ ((float) (double) ordered.getProperty ("inputOrderSetting", {}), 3.0f);
    EXPECT_EQ ((int) ordered.getProperty ("weights", {}), 2);
    EXPECT_EQ ((int) parameters.getProperty ("inputOrderSetting", {}), 0);   // the original is left alone
}
