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
}
