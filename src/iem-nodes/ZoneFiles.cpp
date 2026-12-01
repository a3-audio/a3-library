// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#include "ZoneFiles.h"

namespace a3
{
std::optional<juce::String> ConfigDirectoryReader::readText (const juce::String& name)
{
    const auto file = dir.getChildFile (name);
    if (! file.existsAsFile())
    {
        fail (name, "file is missing in " + dir.getFullPathName());
        return std::nullopt;
    }
    return file.loadFileAsString();
}

std::optional<juce::var> ConfigDirectoryReader::readJson (const juce::String& name)
{
    const auto text = readText (name);
    if (! text)
        return std::nullopt;
    juce::var parsed;
    if (const auto parse = juce::JSON::parse (*text, parsed); parse.failed())
    {
        fail (name, "not valid JSON: " + parse.getErrorMessage());
        return std::nullopt;
    }
    return parsed;
}

std::optional<juce::var> ConfigDirectoryReader::readParameters (const juce::String& name)
{
    auto parsed = readJson (name);
    if (! parsed)
        return std::nullopt;
    if (parsed->getDynamicObject() == nullptr)
    {
        fail (name, "expected a JSON object {id: value}");
        return std::nullopt;
    }
    return parsed;
}

bool ConfigDirectoryReader::fail (const juce::String& name, const juce::String& reason)
{
    error = name + ": " + reason;
    return false;
}

juce::var withOrder (const juce::var& parameters, const char* orderId, float iemOrder)
{
    auto explicitOrder = parameters.clone();
    explicitOrder.getDynamicObject()->setProperty (orderId, iemOrder);
    return explicitOrder;
}

std::optional<ZoneDesign> readZoneDesign (ConfigDirectoryReader& reader, const juce::String& zone)
{
    const auto decoderName = zone + ".decoder.json";
    const auto decoderJson = reader.readText (decoderName);
    const auto parameters = reader.readParameters (zone + ".parameters.json");
    if (! decoderJson || ! parameters)
        return std::nullopt;

    juce::String layoutError;
    auto layout = parseLayout (*decoderJson, *parameters, layoutError);
    if (! layout)
    {
        reader.fail (decoderName, layoutError);
        return std::nullopt;
    }
    return ZoneDesign { std::move (*layout), withOrder (*parameters, "inputOrderSetting", iemOrderThree) };
}

std::optional<ZoneDesign> loadZone (const juce::File& directory, const juce::String& zone, juce::String& error)
{
    ConfigDirectoryReader reader (directory, error);
    return readZoneDesign (reader, zone);
}

bool holdsZoneVariant (const juce::File& directory)
{
    return directory != juce::File() && directory.getChildFile ("main.decoder.json").existsAsFile();
}

std::vector<juce::File> zoneVariants (const juce::File& userRoot, const juce::File& installed)
{
    std::vector<juce::File> variants;
    for (const auto& directory : { userRoot, installed })
        if (holdsZoneVariant (directory))
            variants.push_back (directory);
    if (userRoot == juce::File() || ! userRoot.isDirectory())
        return variants;
    auto saved = userRoot.findChildFiles (juce::File::findDirectories, false);
    saved.sort();
    for (const auto& directory : saved)
        if (holdsZoneVariant (directory) && ! directory.getFileName().startsWithChar ('.'))
            variants.push_back (directory);
    return variants;
}

juce::String zoneVariantName (const juce::File& directory, const juce::File& userRoot)
{
    if (directory.getParentDirectory() != userRoot)
        if (const auto named = juce::JSON::parse (directory.getChildFile ("variant.json").loadFileAsString())["name"].toString();
            named.isNotEmpty())
            return named;
    return directory.getFileName();
}

namespace
{
const juce::String stagingName = ".staging";

double numberOr (const juce::var& object, const char* id, double fallback)
{
    const auto value = object.getProperty (id, juce::var());
    return (value.isInt() || value.isInt64() || value.isDouble()) ? (double) value : fallback;
}

// SimpleDecoder's "weights" choice for what IEM's designed file says (SimpleDecoder applies its own parameter).
double simpleDecoderWeights (const juce::String& fileWeights)
{
    if (fileWeights.equalsIgnoreCase ("maxrE"))
        return 1.0;
    if (fileWeights.equalsIgnoreCase ("inPhase"))
        return 2.0;
    return 0.0;
}

bool holdsControlCharacter (const juce::String& name)
{
    for (auto p = name.getCharPointer(); ! p.isEmpty(); ++p)
        if (*p < 0x20 || *p == 0x7f)
            return true;
    return false;
}

bool folderNamedExists (const juce::File& root, const juce::String& name)
{
    for (const auto& child : root.findChildFiles (juce::File::findFilesAndDirectories, false))
        if (child.getFileName().equalsIgnoreCase (name))
            return true;
    return false;
}

// The staging folder goes once nothing is staged in it any more.
void tidyStaging (const juce::File& root)
{
    const auto staging = root.getChildFile (stagingName);
    if (staging.isDirectory() && staging.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
        staging.deleteFile();
}

// The variant written into <root>/.staging/<name> (variant.json naming it `shownName`) and read back;
// nullopt (the staged copy gone) when it cannot be written or does not load.
std::optional<juce::File> stage (const juce::File& root, const juce::String& name, const juce::String& shownName,
                                 const juce::String& zone, const juce::String& decoderJson, const juce::var& parameters,
                                 juce::String& error)
{
    const auto staged = root.getChildFile (stagingName).getChildFile (name);
    const auto discard = [&] (const juce::String& why) -> std::optional<juce::File>
    {
        staged.deleteRecursively();
        tidyStaging (root);
        error = why;
        return std::nullopt;
    };
    staged.deleteRecursively();   // only ever a leftover of an interrupted save of this very name
    if (parameters.getDynamicObject() == nullptr)
        return discard (zone + ".parameters.json: expected a JSON object {id: value}");
    if (! staged.createDirectory())
        return discard ("cannot create " + staged.getFullPathName());
    if (const auto written = writeZoneFiles (staged, zone, decoderJson, parameters); written.failed())
        return discard (written.getErrorMessage());
    auto named = juce::var (new juce::DynamicObject());
    named.getDynamicObject()->setProperty ("name", shownName);
    const auto variantFile = staged.getChildFile ("variant.json");
    if (! variantFile.replaceWithText (juce::JSON::toString (named) + "\n", false, false, "\n"))
        return discard ("cannot write " + variantFile.getFullPathName());
    juce::String refusal;
    if (! loadZone (staged, zone, refusal))
        return discard (refusal);
    return staged;
}
}

juce::Result writeZoneFiles (const juce::File& directory, const juce::String& zone, const juce::String& decoderJson,
                             const juce::var& parameters)
{
    const auto decoder = directory.getChildFile (zone + ".decoder.json");
    const auto values = directory.getChildFile (zone + ".parameters.json");
    if (! decoder.replaceWithText (decoderJson, false, false, nullptr))
        return juce::Result::fail ("cannot write " + decoder.getFullPathName());
    if (! values.replaceWithText (juce::JSON::toString (parameters) + "\n", false, false, "\n"))
        return juce::Result::fail ("cannot write " + values.getFullPathName());
    return juce::Result::ok();
}

ZoneCrossover zoneCrossoverOf (const juce::var& parameters)
{
    ZoneCrossover crossover;
    if (juce::roundToInt (numberOr (parameters, "swMode", 0)) == 1)
        crossover.subChannel = juce::roundToInt (numberOr (parameters, "swChannel", 1));
    crossover.crossoverHz = (float) numberOr (parameters, "lowPassFrequency", crossover.crossoverHz);
    return crossover;
}

juce::var designedZoneParameters (const juce::var& base, int subChannel, float crossoverHz, const juce::String& designedJson)
{
    auto edited = base.getDynamicObject() != nullptr ? base.clone() : juce::var (new juce::DynamicObject());
    auto* values = edited.getDynamicObject();
    values->setProperty ("swMode", subChannel > 0 ? 1.0 : 0.0);
    if (subChannel > 0)
        values->setProperty ("swChannel", (double) subChannel);
    values->setProperty ("lowPassFrequency", (double) crossoverHz);
    values->setProperty ("highPassFrequency", (double) crossoverHz);
    values->setProperty ("weights", simpleDecoderWeights (juce::JSON::parse (designedJson)["Decoder"]["Weights"].toString()));
    return edited;
}

juce::var defaultZoneParameters()
{
    auto values = juce::var (new juce::DynamicObject());
    auto* object = values.getDynamicObject();
    object->setProperty ("highPassFrequency", 150.0);
    object->setProperty ("inputOrderSetting", 0.0);
    object->setProperty ("lowPassFrequency", 150.0);
    object->setProperty ("lowPassGain", 0.0);
    object->setProperty ("overallGain", 0.0);
    object->setProperty ("swChannel", 1.0);
    object->setProperty ("swMode", 1.0);
    object->setProperty ("useSN3D", 1.0);
    object->setProperty ("weights", 2.0);
    return values;
}

bool isOwnZoneVariant (const juce::File& directory, const juce::File& root)
{
    // The parent must be the root itself, by path: a path holding ".." never matches, and a link could point anywhere.
    return root != juce::File() && directory.getParentDirectory() == root && ! directory.getFileName().startsWithChar ('.')
        && ! directory.getFileName().contains ("..") && directory.isDirectory() && ! directory.isSymbolicLink()
        && ! root.isSymbolicLink();
}

juce::String zoneVariantNameRefusal (const juce::File& root, const juce::String& name)
{
    if (name.trim().isEmpty())
        return "a name must not be blank";
    if (name.containsChar ('/') || name.containsChar ('\\'))
        return "a name must not hold a slash";
    // Exactly isOwnZoneVariant's rule, so a name accepted here can always be found, replaced and deleted.
    if (name.startsWithChar ('.') || name.contains (".."))
        return "a name must not start with a dot or hold two dots in a row";
    if (holdsControlCharacter (name))
        return "a name must not hold a tab or a line break";
    if (folderNamedExists (root, name))
        return "a layout named " + name + " exists";
    return {};
}

std::optional<juce::File> saveZoneVariant (const juce::File& root, const juce::String& name, const juce::String& zone,
                                           const juce::String& decoderJson, const juce::var& parameters, juce::String& error)
{
    error = zoneVariantNameRefusal (root, name);
    if (error.isNotEmpty())
        return std::nullopt;
    if (! root.createDirectory())
    {
        error = "cannot create " + root.getFullPathName();
        return std::nullopt;
    }
    const auto staged = stage (root, name, name, zone, decoderJson, parameters, error);
    if (! staged)
        return std::nullopt;
    const auto target = root.getChildFile (name);
    if (! staged->moveFileTo (target))
    {
        staged->deleteRecursively();
        tidyStaging (root);
        error = "cannot move " + staged->getFullPathName() + " to " + target.getFullPathName();
        return std::nullopt;
    }
    tidyStaging (root);
    error = {};
    return target;
}

std::optional<juce::File> replaceZoneVariant (const juce::File& existing, const juce::File& root, const juce::String& zone,
                                              const juce::String& decoderJson, const juce::var& parameters, juce::String& error)
{
    if (! isOwnZoneVariant (existing, root))
    {
        error = existing.getFullPathName() + " is not one of your own layouts (" + root.getFullPathName() + "): it is never written";
        return std::nullopt;
    }
    const auto name = existing.getFileName();
    const auto staged = stage (root, name, zoneVariantName (existing, {}), zone, decoderJson, parameters, error);
    if (! staged)
        return std::nullopt;
    const auto previous = root.getChildFile (stagingName).getChildFile (name + ".previous");
    previous.deleteRecursively();
    const auto fail = [&] (const juce::String& why) -> std::optional<juce::File>
    {
        staged->deleteRecursively();
        tidyStaging (root);
        error = why;
        return std::nullopt;
    };
    if (! existing.moveFileTo (previous))
        return fail ("cannot move " + existing.getFullPathName() + " aside");
    if (! staged->moveFileTo (existing))
    {
        previous.moveFileTo (existing);
        return fail ("cannot move " + staged->getFullPathName() + " to " + existing.getFullPathName());
    }
    previous.deleteRecursively();
    tidyStaging (root);
    error = {};
    return existing;
}

juce::Result deleteZoneVariant (const juce::File& directory, const juce::File& root)
{
    if (! isOwnZoneVariant (directory, root))
        return juce::Result::fail (directory.getFullPathName() + " is not one of your own layouts (" + root.getFullPathName()
                                   + "): only those can be deleted");
    return directory.deleteRecursively (false) ? juce::Result::ok()
                                               : juce::Result::fail ("cannot delete " + directory.getFullPathName());
}
}
