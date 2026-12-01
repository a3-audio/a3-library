// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// A loudspeaker zone read as a3-core stores it: <zone>.decoder.json (IEM's AllRADecoder output, verbatim)
// and <zone>.parameters.json (SimpleDecoder {id: value}) in one variant directory.
#include <gtest/gtest.h>
#include "SpatialTestData.h"
#include "ZoneFiles.h"
#include <map>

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

namespace
{
// An empty folder tree for the variant walk; each variant is a folder with a main.decoder.json
// (the walk looks no further), some with a variant.json.
struct VariantTree
{
    VariantTree() { root = juce::File::createTempFile ("a3-variants"); root.createDirectory(); }
    ~VariantTree() { root.deleteRecursively(); }

    juce::File variant (const juce::String& path, const juce::String& name = {}) const
    {
        const auto directory = root.getChildFile (path);
        directory.createDirectory();
        directory.getChildFile ("main.decoder.json").replaceWithText ("{}");
        if (name.isNotEmpty())
            directory.getChildFile ("variant.json").replaceWithText ("{\"name\": \"" + name + "\"}");
        return directory;
    }

    juce::File root;
};
}

TEST (ZoneVariants, OnlyAMainDecoderMakesAVariant)
{
    VariantTree tree;
    EXPECT_TRUE (a3::holdsZoneVariant (tree.variant ("a")));
    const auto boothOnly = tree.root.getChildFile ("b");
    boothOnly.createDirectory();
    boothOnly.getChildFile ("booth.decoder.json").replaceWithText ("{}");
    EXPECT_FALSE (a3::holdsZoneVariant (boothOnly));
    EXPECT_FALSE (a3::holdsZoneVariant (tree.root.getChildFile ("missing")));
    EXPECT_TRUE (a3::holdsZoneVariant (a3test::shippedSpatialDirectory));
}

// a3-core's ZONES page order: the user's root, then the package's, each if it holds one; then the
// user's own variants by folder name, hidden folders and folders without a main decoder left out.
TEST (ZoneVariants, TheWalkIsTheCoresOrder)
{
    VariantTree tree;
    const auto user = tree.root.getChildFile ("user");
    const auto installed = tree.variant ("usr/share/a3-engine/spatial", "Default 4.1");
    const auto zebra = tree.variant ("user/zebra");
    const auto alpha = tree.variant ("user/alpha");
    tree.variant ("user/.hidden");
    user.getChildFile ("empty").createDirectory();

    EXPECT_EQ (a3::zoneVariants (user, installed), (std::vector<juce::File> { installed, alpha, zebra }));

    tree.variant ("user");
    EXPECT_EQ (a3::zoneVariants (user, installed), (std::vector<juce::File> { user, installed, alpha, zebra }));
}

TEST (ZoneVariants, NeitherFolderThereIsNoVariant)
{
    VariantTree tree;
    EXPECT_TRUE (a3::zoneVariants (tree.root.getChildFile ("user"), tree.root.getChildFile ("usr")).empty());
    EXPECT_TRUE (a3::zoneVariants ({}, {}).empty()) << "no place given, nothing looked at";
    EXPECT_FALSE (a3::holdsZoneVariant ({}));
}

// A package variant goes by its variant.json "name"; the user's own folders by their folder name
// (the name the user gave it when saving); no name, or no readable one: the folder name.
TEST (ZoneVariants, NamesAsTheCoreShowsThem)
{
    VariantTree tree;
    const auto user = tree.root.getChildFile ("user");
    EXPECT_EQ (a3::zoneVariantName (tree.variant ("usr/spatial", "Default 4.1"), user), "Default 4.1");
    EXPECT_EQ (a3::zoneVariantName (tree.variant ("user/my-room", "Saved as"), user), "my-room");
    EXPECT_EQ (a3::zoneVariantName (tree.variant ("usr/plain"), user), "plain");
    const auto broken = tree.variant ("usr/broken");
    broken.getChildFile ("variant.json").replaceWithText ("{ not json");
    EXPECT_EQ (a3::zoneVariantName (broken, user), "broken");
}

// Writing a zone variant of one's own (A3 Tunes' layout editor): the three files, staged, read back
// through loadZone before they are kept, so a variant that does not load is never left behind.
namespace
{
struct WriteRoot
{
    WriteRoot() { root.createDirectory(); }
    ~WriteRoot() { root.getParentDirectory().deleteRecursively(); }

    juce::StringArray entries() const   // every name directly in the root, hidden ones included
    {
        juce::StringArray names;
        for (const auto& child : root.findChildFiles (juce::File::findFilesAndDirectories, false))
            names.add (child.getFileName());
        names.sort (false);
        return names;
    }

    juce::File root = juce::File::createTempFile ("a3-variants").getChildFile ("layouts");
};

juce::String shippedDecoderText()
{
    return a3test::shippedSpatialDirectory.getChildFile ("main.decoder.json").loadFileAsString();
}

juce::var shippedParameters()
{
    return juce::JSON::parse (a3test::shippedSpatialDirectory.getChildFile ("main.parameters.json").loadFileAsString());
}

// The 6.1 booth's design, saved as a main zone: another layout to replace one with.
juce::String boothDecoderText()
{
    return a3test::booth61SpatialDirectory.getChildFile ("booth.decoder.json").loadFileAsString();
}

juce::var boothParameters()
{
    return juce::JSON::parse (a3test::booth61SpatialDirectory.getChildFile ("booth.parameters.json").loadFileAsString());
}

std::map<juce::String, juce::String> filesIn (const juce::File& directory)
{
    std::map<juce::String, juce::String> files;
    for (const auto& file : directory.findChildFiles (juce::File::findFiles, true))
        files[file.getRelativePathFrom (directory)] = file.loadFileAsString();
    return files;
}
}

TEST (ZoneVariantWrite, TheThreeFilesAreWrittenAndReadBack)
{
    WriteRoot tree;
    juce::String error;
    const auto saved = a3::saveZoneVariant (tree.root, "Club 4", "main", shippedDecoderText(), shippedParameters(), error);
    ASSERT_TRUE (saved.has_value()) << error;
    EXPECT_EQ (*saved, tree.root.getChildFile ("Club 4"));
    EXPECT_TRUE (error.isEmpty());
    EXPECT_EQ (saved->getChildFile ("main.decoder.json").loadFileAsString(), shippedDecoderText()) << "IEM's file, verbatim";
    EXPECT_EQ (juce::JSON::toString (juce::JSON::parse (saved->getChildFile ("main.parameters.json").loadFileAsString())),
               juce::JSON::toString (shippedParameters()));
    EXPECT_EQ (a3::zoneVariantName (*saved, {}), "Club 4") << "variant.json names it";
    EXPECT_EQ (filesIn (*saved).size(), 3u);
    EXPECT_TRUE (a3::loadZone (*saved, "main", error).has_value()) << error;
    EXPECT_EQ (tree.entries(), juce::StringArray { "Club 4" }) << "no staging folder left behind";
}

TEST (ZoneVariantWrite, AVariantThatDoesNotLoadIsNeverLeftBehind)
{
    WriteRoot tree;
    juce::String error;
    // IEM's file without its routing: written, then refused by the read back.
    auto broken = juce::JSON::parse (shippedDecoderText());
    broken["Decoder"].getDynamicObject()->removeProperty ("Routing");
    EXPECT_FALSE (a3::saveZoneVariant (tree.root, "Club", "main", juce::JSON::toString (broken), shippedParameters(), error));
    EXPECT_TRUE (error.startsWith ("main.decoder.json: ")) << error;
    EXPECT_TRUE (tree.entries().isEmpty()) << tree.entries().joinIntoString (", ");

    EXPECT_FALSE (a3::saveZoneVariant (tree.root, "Club", "main", shippedDecoderText(), juce::var ("not an object"), error));
    EXPECT_TRUE (error.isNotEmpty());
    EXPECT_TRUE (tree.entries().isEmpty()) << tree.entries().joinIntoString (", ");
}

TEST (ZoneVariantWrite, NamesThatCollideOrHoldAPathAreRefusedInPlainWords)
{
    WriteRoot tree;
    juce::String error;
    ASSERT_TRUE (a3::saveZoneVariant (tree.root, "Club", "main", shippedDecoderText(), shippedParameters(), error)) << error;
    for (const auto* name : { "", "   ", "a/b", "a\\b", ".5", ".hidden", "..", "a..b", "Club...", "Club", "club", "tab\there" })
    {
        EXPECT_TRUE (a3::zoneVariantNameRefusal (tree.root, name).isNotEmpty()) << "'" << name << "'";
        EXPECT_FALSE (a3::saveZoneVariant (tree.root, name, "main", shippedDecoderText(), shippedParameters(), error)) << name;
        EXPECT_EQ (error, a3::zoneVariantNameRefusal (tree.root, name));
    }
    EXPECT_EQ (tree.entries(), juce::StringArray { "Club" }) << "nothing written for a refused name";
    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, "Club"), "a layout named Club exists");
    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, ".5"), "a name must not start with a dot or hold two dots in a row");
    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, "a..b"), "a name must not start with a dot or hold two dots in a row");
    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, "a/b"), "a name must not hold a slash");
    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, " "), "a name must not be blank");
    EXPECT_TRUE (a3::zoneVariantNameRefusal (tree.root, "Club 5-1").isEmpty());
    EXPECT_TRUE (a3::zoneVariantNameRefusal (tree.root, "Club 5.1").isEmpty()) << "an inner dot is fine";
}

TEST (ZoneVariantWrite, ANameWithAnInnerDotIsSavedFoundReplacedAndDeleted)
{
    WriteRoot tree;
    juce::String error;
    const juce::String name = "Club 5.1";
    ASSERT_TRUE (a3::zoneVariantNameRefusal (tree.root, name).isEmpty());
    const auto saved = a3::saveZoneVariant (tree.root, name, "main", shippedDecoderText(), shippedParameters(), error);
    ASSERT_TRUE (saved) << error;
    EXPECT_EQ (saved->getFileName(), name);
    EXPECT_TRUE (a3::isOwnZoneVariant (*saved, tree.root));
    EXPECT_EQ (a3::zoneVariants (tree.root, {}), (std::vector<juce::File> { *saved }));
    EXPECT_EQ (a3::zoneVariantName (*saved, tree.root), name);

    const auto replaced = a3::replaceZoneVariant (*saved, tree.root, "main", boothDecoderText(), boothParameters(), error);
    ASSERT_TRUE (replaced) << error;
    EXPECT_EQ (*replaced, *saved);
    EXPECT_EQ (saved->getChildFile ("main.decoder.json").loadFileAsString(), boothDecoderText());
    EXPECT_EQ (tree.entries(), juce::StringArray { name });

    EXPECT_EQ (a3::zoneVariantNameRefusal (tree.root, name), "a layout named " + name + " exists");
    ASSERT_TRUE (a3::deleteZoneVariant (*saved, tree.root).wasOk());
    EXPECT_FALSE (saved->exists());
    EXPECT_TRUE (tree.entries().isEmpty());
}

TEST (ZoneVariantWrite, AnOwnVariantIsReplacedWhole)
{
    WriteRoot tree;
    juce::String error;
    const auto club = a3::saveZoneVariant (tree.root, "Club", "main", shippedDecoderText(), shippedParameters(), error);
    ASSERT_TRUE (club) << error;
    const auto replaced = a3::replaceZoneVariant (*club, tree.root, "main", boothDecoderText(), boothParameters(), error);
    ASSERT_TRUE (replaced) << error;
    EXPECT_EQ (*replaced, *club);
    EXPECT_EQ (club->getChildFile ("main.decoder.json").loadFileAsString(), boothDecoderText());
    const auto zone = a3::loadZone (*club, "main", error);
    ASSERT_TRUE (zone) << error;
    EXPECT_EQ (zone->layout.numOutputs(), 9);
    EXPECT_EQ (a3::zoneVariantName (*club, {}), "Club");
    EXPECT_EQ (tree.entries(), juce::StringArray { "Club" });

    // One made by hand, its variant.json naming it otherwise than its folder: the name stays.
    club->getChildFile ("variant.json").replaceWithText ("{\"name\": \"Club 6.1\"}");
    ASSERT_TRUE (a3::replaceZoneVariant (*club, tree.root, "main", shippedDecoderText(), shippedParameters(), error)) << error;
    EXPECT_EQ (a3::zoneVariantName (*club, {}), "Club 6.1");
}

TEST (ZoneVariantWrite, AFailedReplaceKeepsTheOldOne)
{
    WriteRoot tree;
    juce::String error;
    const auto club = a3::saveZoneVariant (tree.root, "Club", "main", shippedDecoderText(), shippedParameters(), error);
    ASSERT_TRUE (club) << error;
    const auto before = filesIn (*club);
    EXPECT_FALSE (a3::replaceZoneVariant (*club, tree.root, "main", "{ not json", shippedParameters(), error));
    EXPECT_TRUE (error.isNotEmpty());
    EXPECT_EQ (filesIn (*club), before);
    EXPECT_EQ (tree.entries(), juce::StringArray { "Club" });
}

// Only a direct, visible, real child of the root is one's own: an installed variant (a3-core's) is
// never written or deleted, nor a link that points at one.
TEST (ZoneVariantWrite, OnlyOwnVariantsAreReplacedOrDeleted)
{
    WriteRoot tree;
    ScratchDirectory core;
    const auto coreFiles = filesIn (core.root());
    juce::String error;
    EXPECT_FALSE (a3::isOwnZoneVariant (core.root(), tree.root));
    EXPECT_FALSE (a3::replaceZoneVariant (core.root(), tree.root, "main", boothDecoderText(), boothParameters(), error));
    EXPECT_TRUE (error.isNotEmpty());
    EXPECT_TRUE (a3::deleteZoneVariant (core.root(), tree.root).failed());

    const auto link = tree.root.getChildFile ("linked");
    ASSERT_TRUE (core.root().createSymbolicLink (link, true));
    EXPECT_FALSE (a3::isOwnZoneVariant (link, tree.root));
    EXPECT_FALSE (a3::replaceZoneVariant (link, tree.root, "main", boothDecoderText(), boothParameters(), error));
    EXPECT_TRUE (a3::deleteZoneVariant (link, tree.root).failed());
    EXPECT_EQ (filesIn (core.root()), coreFiles) << "an installed variant is never written";

    const auto own = a3::saveZoneVariant (tree.root, "Mine", "main", shippedDecoderText(), shippedParameters(), error);
    ASSERT_TRUE (own) << error;
    EXPECT_TRUE (a3::isOwnZoneVariant (*own, tree.root));
    EXPECT_TRUE (a3::deleteZoneVariant (*own, tree.root).wasOk());
    EXPECT_FALSE (own->exists());
    EXPECT_FALSE (a3::isOwnZoneVariant (tree.root.getChildFile (".staging"), tree.root));
}

// What the Core's SPEAKERS page writes beside a designed decoder: the file's parameters with the sub,
// the crossover and IEM's weights of the design (SimpleDecoder applies its own weights parameter).
TEST (ZoneVariantWrite, TheParametersOfADesignCarryTheSubCrossoverAndWeights)
{
    auto designed = juce::JSON::parse (shippedDecoderText());
    designed["Decoder"].getDynamicObject()->setProperty ("Weights", "maxrE");
    const auto base = shippedParameters();
    const auto values = a3::designedZoneParameters (base, 3, 120.0f, juce::JSON::toString (designed));
    EXPECT_EQ ((double) values["swMode"], 1.0);
    EXPECT_EQ ((double) values["swChannel"], 3.0);
    EXPECT_EQ ((double) values["lowPassFrequency"], 120.0);
    EXPECT_EQ ((double) values["highPassFrequency"], 120.0);
    EXPECT_EQ ((double) values["weights"], 1.0);
    EXPECT_EQ ((double) values["useSN3D"], 1.0) << "the rest as the base has it";
    EXPECT_EQ ((double) base["swChannel"], 1.0) << "the base is not changed";

    const auto noSub = a3::designedZoneParameters (base, 0, 150.0f, shippedDecoderText());
    EXPECT_EQ ((double) noSub["swMode"], 0.0);
    EXPECT_EQ ((double) noSub["weights"], 2.0) << "the shipped design is inPhase";

    EXPECT_EQ (a3::zoneCrossoverOf (base).subChannel, 1);
    EXPECT_EQ (a3::zoneCrossoverOf (base).crossoverHz, 150.0f);
    EXPECT_EQ (a3::zoneCrossoverOf (noSub).subChannel, 0);
    EXPECT_EQ (a3::zoneCrossoverOf (juce::var()).crossoverHz, 150.0f);
}

// A new layout starts from the parameters a3-core ships for its main zone.
TEST (ZoneVariantWrite, ANewLayoutStartsFromTheCoresShippedParameters)
{
    EXPECT_EQ (juce::JSON::toString (a3::defaultZoneParameters()), juce::JSON::toString (shippedParameters()));
}
