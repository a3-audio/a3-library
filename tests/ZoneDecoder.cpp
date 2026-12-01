// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// One loudspeaker zone's decoder, held against what a3-core's own zone made before it moved here.
// data/zone-golden/decoder-<layout>.f32 was recorded by a3-core's ZoneDecoderGolden test at a3-core
// 1d208b4e (the zone's ports after render at level 1.0: PurestGain at 0 dB and an open SilenceFade are
// exact identities, so that is the decoder alone). Raw float32, little endian, port-major (sub, then tops).
#include <gtest/gtest.h>
#include <cmath>
#include <cstring>
#include "SpatialTestData.h"
#include "ZoneDecoder.h"
#include "ZoneFiles.h"

namespace
{
constexpr double rate = 44100.0;
constexpr int block = 128;
constexpr int impulseSpacing = 384;
constexpr int noiseFrames = 2048;
constexpr int frames = 16 * impulseSpacing + noiseFrames;   // 8192
constexpr int calls[] { 128, 61, 128, 3, 128, 64 };          // as the recording was made

// IEM's filters are compiled without -ffp-contract=off, so another compiler or machine may round a
// step differently; on the machine that recorded it the comparison is exact (the test prints it).
constexpr float relativeTolerance = 1e-5f;   // of the recording's peak: -100 dB

using Ports = std::vector<std::vector<float>>;

// The recording's B-format: a 0.5 impulse on each ACN channel in turn, then seeded noise on all 16.
juce::AudioBuffer<float> knownBFormat()
{
    juce::AudioBuffer<float> bus (16, frames);
    bus.clear();
    for (int ch = 0; ch < 16; ++ch)
        bus.setSample (ch, ch * impulseSpacing, 0.5f);
    uint32_t seed = 0x1234567u;
    for (int i = 16 * impulseSpacing; i < frames; ++i)
        for (int ch = 0; ch < 16; ++ch)
        {
            seed = seed * 1664525u + 1013904223u;
            bus.setSample (ch, i, ((float) (seed >> 8) / (float) (1u << 24) - 0.5f) * 0.5f);
        }
    return bus;
}

a3::ZoneDesign zoneOf (const juce::File& directory, const char* zone)
{
    juce::String error;
    auto design = a3::loadZone (directory, zone, error);
    if (! design)
        throw std::runtime_error (error.toStdString());
    return *design;
}

template <typename EachCall>
void inCalls (EachCall&& each)
{
    int call = 0;
    for (int offset = 0; offset < frames;)
    {
        const int count = std::min (calls[call++ % (int) std::size (calls)], frames - offset);
        each (offset, count);
        offset += count;
    }
}

// Every port written straight from the decoder by emit, one call at a time, at the call's offset.
Ports decoded (const a3::ZoneDesign& design)
{
    a3::ZoneDecoder zone (design, "golden");
    zone.prepare (rate, block);
    Ports ports ((size_t) zone.ports(), std::vector<float> ((size_t) frames));
    std::vector<float*> destinations;
    for (auto& port : ports)
        destinations.push_back (port.data());

    const auto bus = knownBFormat();
    juce::AudioBuffer<float> chunk (16, block);
    inCalls ([&] (int offset, int count)
    {
        for (int ch = 0; ch < 16; ++ch)
            chunk.copyFrom (ch, 0, bus, ch, offset, count);
        zone.process (chunk, count);
        zone.emit (destinations.data(), (int) destinations.size(), offset, count);
    });
    return ports;
}

void expectMatchesRecording (const Ports& ports, const char* layout)
{
    const auto file = juce::File (A3_ZONE_GOLDEN_DATA).getChildFile (juce::String ("decoder-") + layout + ".f32");
    juce::MemoryBlock data;
    ASSERT_TRUE (file.loadFileAsData (data)) << file.getFullPathName();
    ASSERT_EQ (data.getSize(), sizeof (float) * ports.size() * (size_t) frames) << file.getFileName();
    const auto* golden = static_cast<const float*> (data.getData());
    size_t exact = 0, total = 0;
    float worst = 0.0f, peak = 0.0f;
    for (const auto& port : ports)
        for (float sample : port)
        {
            const float expected = golden[total++];
            exact += std::memcmp (&sample, &expected, sizeof (float)) == 0 ? 1 : 0;
            worst = std::max (worst, std::abs (sample - expected));
            peak = std::max (peak, std::abs (expected));
        }
    EXPECT_GT (peak, 1e-3f) << file.getFileName() << ": the recording is silent";
    EXPECT_LE (worst, relativeTolerance * peak) << file.getFileName();
    std::printf ("  %s: %zu of %zu samples bit-exact, worst |difference| %g\n", file.getFileName().toRawUTF8(),
                 exact, total, (double) worst);
}
}

TEST (ZoneDecoder, TheDefaultMainDecodesAsTheCoreDid)
{
    expectMatchesRecording (decoded (zoneOf (a3test::shippedSpatialDirectory, "main")), "default-4.1-main");
}

TEST (ZoneDecoder, TheSixPointOneBoothDecodesAsTheCoreDid)
{
    expectMatchesRecording (decoded (zoneOf (a3test::booth61SpatialDirectory, "booth")), "reaper-booth-6.1");
}

TEST (ZoneDecoder, ThePortsAreTheSubThenTheTopsInRoutingOrder)
{
    const a3::ZoneDecoder sixOne (zoneOf (a3test::booth61SpatialDirectory, "booth"), "booth");
    EXPECT_TRUE (sixOne.hasSub());
    EXPECT_EQ (sixOne.ports(), 7);
    EXPECT_EQ (sixOne.numOutputs(), 9);   // decoder channels 7 and 8 are routed nowhere
    EXPECT_EQ (sixOne.channelOf (0), 1);
    EXPECT_EQ (sixOne.channelOf (6), 9);
}

// A port reads its decoder channel: an impulse on W reaches each port as that channel's sample.
TEST (ZoneDecoder, APortIsItsDecoderChannel)
{
    a3::ZoneDecoder zone (zoneOf (a3test::booth61SpatialDirectory, "booth"), "booth");
    zone.prepare (rate, block);
    juce::AudioBuffer<float> bus (16, block);
    bus.clear();
    bus.setSample (0, 0, 1.0f);
    zone.process (bus, block);
    for (int p = 0; p < zone.ports(); ++p)
        EXPECT_EQ (zone.port (p), zone.channels()[zone.channelOf (p) - 1]) << p;
}

// emit skips a null destination, writes at the offset, and leaves a port beyond the given ones alone.
TEST (ZoneDecoder, EmitWritesEachGivenPortAtTheOffset)
{
    a3::ZoneDecoder zone (zoneOf (a3test::shippedSpatialDirectory, "main"), "main");
    zone.prepare (rate, block);
    juce::AudioBuffer<float> bus (16, block);
    bus.clear();
    for (int i = 0; i < block; ++i)
        bus.setSample (0, i, 0.25f);
    zone.process (bus, 32);

    std::vector<float> sub (64, -1.0f), top1 (64, -1.0f);
    float* destinations[] { sub.data(), nullptr, top1.data() };
    zone.emit (destinations, 2, 10, 32);   // two given: sub and (null) top 1
    for (int i = 0; i < 32; ++i)
        EXPECT_EQ (sub[(size_t) (10 + i)], zone.port (0)[i]);
    EXPECT_EQ (sub[9], -1.0f);
    EXPECT_EQ (sub[42], -1.0f);
    EXPECT_EQ (top1[10], -1.0f);   // the third was not given
}

TEST (ZoneDecoder, ParametersIemRefusesThrowNamingTheFile)
{
    auto design = zoneOf (a3test::shippedSpatialDirectory, "main");
    design.parameters.getDynamicObject()->setProperty ("weightz", 2.0);
    try
    {
        a3::ZoneDecoder zone (design, "main");
        FAIL() << "accepted an unknown parameter";
    }
    catch (const std::runtime_error& e)
    {
        EXPECT_TRUE (juce::String (e.what()).startsWith ("main.parameters.json: ")) << e.what();
        EXPECT_TRUE (juce::String (e.what()).contains ("weightz")) << e.what();
    }
}
