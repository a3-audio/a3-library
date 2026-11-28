// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// The patched DualDelay node with the shipped fx data applied as it is in the file. The cases that
// need the engine's own code (DelayLoop's tempo, SpatialConfig choosing the order) stay in a3-core.
#include <gtest/gtest.h>
#include <cstdlib>
#include <unistd.h>
#include "IemNode.h"
#include "SpatialTestData.h"
#include "a3-delay/DelayParameters.h"

namespace
{
constexpr int busChannels = 16;
constexpr double sampleRate = 44100.0;
constexpr int blockSize = 64;

juce::var shippedFx()
{
    return juce::JSON::parse (a3test::shippedSpatialDirectory.getChildFile ("fx.parameters.json").loadFileAsString());
}

std::unique_ptr<a3::IemNode> makeDualDelay()
{
    auto node = a3::IemNode::create (a3::IemKind::dualDelay, busChannels, busChannels);
    EXPECT_TRUE (node != nullptr);
    EXPECT_TRUE (node->setParameters (shippedFx()).wasOk());
    return node;
}

// Feeds `input` (channel 0 only) in blocks.
void render (a3::IemNode& node, const std::vector<float>& input)
{
    juce::AudioBuffer<float> io (busChannels, blockSize);
    for (size_t start = 0; start < input.size(); start += blockSize)
    {
        const int n = (int) std::min ((size_t) blockSize, input.size() - start);
        io.clear();
        io.copyFrom (0, 0, input.data() + start, n);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), busChannels, 0, n);
        node.process (view);
    }
}
}

TEST (DualDelay, NeverListensForOscAndWritesNothingUnderHome)
{
    const auto fakeHome = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dualdelay-home-test-" + juce::String (getpid()));
    ASSERT_TRUE (fakeHome.createDirectory().wasOk());
    const char* oldHome = std::getenv ("HOME");
    const std::string saved = oldHome != nullptr ? oldHome : "";
    ASSERT_EQ (setenv ("HOME", fakeHome.getFullPathName().toRawUTF8(), 1), 0);
    {
        auto node = makeDualDelay();
        node->prepare (sampleRate, blockSize);
        render (*node, std::vector<float> (6400, 0.1f));
        EXPECT_FALSE (node->listensForOsc());
    }
    setenv ("HOME", saved.c_str(), 1);
    EXPECT_EQ (fakeHome.findChildFiles (juce::File::findFilesAndDirectories, true).size(), 0);
    fakeHome.deleteRecursively();
}

TEST (DualDelay, DataParametersAreLegal)
{
    auto node = makeDualDelay();
    const auto fx = shippedFx();
    const auto* object = fx.getDynamicObject();
    ASSERT_TRUE (object != nullptr);
    for (const auto& property : object->getProperties())
    {
        const auto id = property.name.toString();
        ASSERT_TRUE (node->rawParameter (id) != nullptr) << "unknown id: " << id.toRawUTF8();
        const float value = (float) (double) property.value;
        EXPECT_NEAR (node->legalValue (id, value), value, 1e-3f * std::max (1.0f, std::abs (value))) << id.toStdString();
    }
}

// R5: SPREAD turns the lines, so both rotate (warp left yaw and pitch inert) at the default spread,
// with no tilt; the cutoffs are COLOR's centre (R4).
TEST (DualDelay, TheShippedDataRotatesAtTheDefaultSpread)
{
    auto node = makeDualDelay();
    for (const auto& [id, value] : std::initializer_list<std::pair<const char*, float>> {
             { "transformModeL", 0.0f }, { "transformModeR", 0.0f }, { "pitchL", 0.0f }, { "pitchR", 0.0f },
             { "rollL", 0.0f }, { "rollR", 0.0f }, { "yawL", 60.0f }, { "yawR", -60.0f },
             { "HPcutOffL", 233.0f }, { "HPcutOffR", 233.0f }, { "LPcutOffL", 8000.0f }, { "LPcutOffR", 8000.0f } })
        EXPECT_FLOAT_EQ (node->rawParameter (id)->load(), value) << id;
}

// The line's floor in DelayParameters is DualDelay's own: its legal delayBPM starts there.
TEST (DualDelay, TheLineIsAsLongAsDelayParametersSays)
{
    auto node = makeDualDelay();
    EXPECT_FLOAT_EQ (node->legalValue ("delayBPML", 0.0f), a3::delay::lowestDelayBpm);
    EXPECT_FLOAT_EQ (node->legalValue ("delayMultL", 0.0f), 1.0f);
}
