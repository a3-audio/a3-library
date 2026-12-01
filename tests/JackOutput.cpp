// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
// The JACK client with N named output ports that StemDeck and A3 Tunes share. The render step runs
// without a server; the client itself against a private jackd (dummy backend, PrivateJackServer.h),
// skipped where jackd is not installed.
#include "PrivateJackServer.h"

#include <a3-links/JackOutput.h>
#include <a3-links/PortRenderer.h>

#include <gtest/gtest.h>
#include <juce_events/juce_events.h>

#include <array>
#include <atomic>
#include <functional>

namespace
{
using a3::links::JackOutput;
using a3::links::LinkMap;
using a3::links::PortRenderer;

// Channel c of every block holds (c + 1) / 8; counts its calls.
class LevelSource : public juce::AudioSource
{
public:
    void prepareToPlay (int block, double rate) override
    {
        preparedBlock = block;
        preparedRate = rate;
        ++prepares;
    }
    void releaseResources() override { ++releases; }
    void getNextAudioBlock (const juce::AudioSourceChannelInfo& info) override
    {
        for (int c = 0; c < info.buffer->getNumChannels(); ++c)
            juce::FloatVectorOperations::fill (info.buffer->getWritePointer (c, info.startSample), level (c), info.numSamples);
        lastBlock = info.numSamples;
        ++blocks;
    }
    static float level (int channel) { return (float) (channel + 1) / 8.0f; }

    std::atomic<int> preparedBlock { 0 }, prepares { 0 }, releases { 0 }, lastBlock { 0 }, blocks { 0 };
    std::atomic<double> preparedRate { 0.0 };
};

// Runs the message loop (the linker's timer and async updates) until `done` or the time is up.
bool pumpUntil (const std::function<bool()>& done, int timeoutMs = 4000)
{
    const auto until = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;
    while (! done())
    {
        if (juce::Time::getMillisecondCounter() > until)
            return false;
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }
    return true;
}

// Another program in the graph with input ports: what it hears, and whether a port of it is linked.
class Peer
{
public:
    Peer (const char* name, int inputs)
    {
        jack_status_t status {};
        client = jack_client_open (name, JackNoStartServer, &status);
        if (client == nullptr)
            return;
        clientName = jack_get_client_name (client);
        for (int i = 0; i < inputs; ++i)
            ports.push_back (jack_port_register (client, ("in_" + std::to_string (i + 1)).c_str(),
                                                 JACK_DEFAULT_AUDIO_TYPE, JackPortIsInput, 0));
        jack_set_process_callback (client, process, this);
        jack_activate (client);
    }
    ~Peer()
    {
        if (client != nullptr)
            jack_client_close (client);
    }
    bool open() const { return client != nullptr; }
    std::string port (int index) const { return clientName + ":in_" + std::to_string (index + 1); }
    float heard (int index) const { return last[(size_t) index].load(); }
    bool linked (int index) const { return jack_port_connected (ports[(size_t) index]) > 0; }

private:
    static int process (jack_nframes_t frames, void* arg)
    {
        auto& self = *static_cast<Peer*> (arg);
        for (size_t i = 0; i < self.ports.size(); ++i)
            self.last[i] = static_cast<const float*> (jack_port_get_buffer (self.ports[i], frames))[frames - 1];
        return 0;
    }

    jack_client_t* client = nullptr;
    std::string clientName;
    std::vector<jack_port_t*> ports;
    std::array<std::atomic<float>, 8> last {};
};

#define NEED_SERVER(server)                                                                   \
    if (! (server).running())                                                                 \
        GTEST_SKIP() << "no jackd on this machine: the client is not tested against a server"
}

// ---- the render step, no server ---------------------------------------------------------------

TEST (PortRenderer, TheSourceFillsEveryPortInOrder)
{
    PortRenderer renderer;
    renderer.prepare (40, 128);   // more than JUCE's 32 preallocated channel pointers
    LevelSource source;
    std::vector<std::vector<float>> ports (40, std::vector<float> (128, -1.0f));
    std::vector<float*> destinations;
    for (auto& port : ports)
        destinations.push_back (port.data());

    renderer.render (source, destinations.data(), 100);

    for (int c = 0; c < 40; ++c)
    {
        EXPECT_FLOAT_EQ (ports[(size_t) c][0], LevelSource::level (c));
        EXPECT_FLOAT_EQ (ports[(size_t) c][99], LevelSource::level (c));
        EXPECT_FLOAT_EQ (ports[(size_t) c][100], -1.0f) << "past the block nothing is written";
    }
    EXPECT_EQ (source.lastBlock.load(), 100);
}

// The audio thread's promise: a block up to the prepared size renders into the buffer prepared for it.
TEST (PortRenderer, ABlockUpToThePreparedSizeKeepsItsBuffer)
{
    PortRenderer renderer;
    renderer.prepare (5, 256);
    LevelSource source;
    std::vector<std::vector<float>> ports (5, std::vector<float> (1024));
    std::vector<float*> destinations;
    for (auto& port : ports)
        destinations.push_back (port.data());

    const auto* storage = renderer.storage();
    for (int frames : { 256, 61, 3, 256 })
    {
        renderer.render (source, destinations.data(), frames);
        EXPECT_EQ (renderer.storage(), storage) << frames << " frames";
    }
    EXPECT_EQ (renderer.preparedFrames(), 256);

    // A larger block than JACK announced still plays (it grows, which allocates: the fallback).
    renderer.render (source, destinations.data(), 1024);
    EXPECT_FLOAT_EQ (ports[4][1023], LevelSource::level (4));
    EXPECT_GE (renderer.preparedFrames(), 1024);
}

// ---- the client against a private jackd -------------------------------------------------------

TEST (JackOutput, WithoutAServerItSaysSoAndStartsNone)
{
    ::setenv ("JACK_NO_START_SERVER", "1", 1);
    const char* before = std::getenv ("JACK_DEFAULT_SERVER");
    const std::string saved = before != nullptr ? before : "";
    ::setenv ("JACK_DEFAULT_SERVER", ("a3-test-none-" + std::to_string ((long) ::getpid())).c_str(), 1);

    JackOutput output;
    LevelSource source;
    EXPECT_EQ (output.open ("a3-test-out", { "main_sub" }, source), "No JACK server reachable");
    EXPECT_FALSE (output.isRunning());
    EXPECT_TRUE (output.playbackPorts().isEmpty());

    if (before != nullptr)
        ::setenv ("JACK_DEFAULT_SERVER", saved.c_str(), 1);
    else
        ::unsetenv ("JACK_DEFAULT_SERVER");
}

TEST (JackOutput, RegistersItsNamedPortsAndPreparesTheSource)
{
    PrivateJackServer server;
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_sub", "main_top_1", "main_top_2" }, source), "");
    EXPECT_TRUE (output.isRunning());
    EXPECT_EQ (output.getClientName(), "a3-test-out");
    EXPECT_EQ (output.getNumPorts(), 3);
    EXPECT_EQ (source.preparedBlock.load(), PrivateJackServer::period);
    EXPECT_DOUBLE_EQ (source.preparedRate.load(), 44100.0);

    jack_status_t status {};
    auto* probe = jack_client_open ("a3-test-look", JackNoStartServer, &status);
    ASSERT_NE (probe, nullptr);
    for (const char* name : { "a3-test-out:main_sub", "a3-test-out:main_top_1", "a3-test-out:main_top_2" })
    {
        auto* port = jack_port_by_name (probe, name);
        ASSERT_NE (port, nullptr) << name;
        EXPECT_TRUE ((jack_port_flags (port) & JackPortIsOutput) != 0) << name;
    }
    jack_client_close (probe);

    output.close();
    EXPECT_FALSE (output.isRunning());
    EXPECT_EQ (source.releases.load(), 1);
}

// The graph's playback ports (a sound card's, physical), in the graph's order: what a speaker output
// links to by default, one port per output.
TEST (JackOutput, ListsThePlaybackPortsInTheGraphsOrder)
{
    PrivateJackServer server (6);
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_top_1" }, source), "");
    Peer program ("a3-test-peer", 2);   // another program's inputs are not playback ports
    ASSERT_TRUE (program.open());
    EXPECT_EQ (output.playbackPorts(), juce::StringArray ({ "system:playback_1", "system:playback_2", "system:playback_3",
                                                            "system:playback_4", "system:playback_5", "system:playback_6" }));
}

TEST (JackOutput, PlaysTheSourceOnTheLinkedPorts)
{
    PrivateJackServer server;
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_sub", "main_top_1" }, source), "");
    Peer peer ("a3-test-peer", 2);
    ASSERT_TRUE (peer.open());

    LinkMap map;
    map.jack["main_sub"] = { peer.port (1) };     // crossed on purpose: the map decides, not the order
    map.jack["main_top_1"] = { peer.port (0) };
    output.keepLinks (map);

    EXPECT_TRUE (pumpUntil ([&] { return output.isPortConnected (0) && output.isPortConnected (1); }));
    EXPECT_TRUE (pumpUntil ([&] { return peer.heard (1) == LevelSource::level (0) && peer.heard (0) == LevelSource::level (1); }))
        << peer.heard (0) << " " << peer.heard (1);
    EXPECT_EQ (output.getNumConnectedPorts(), 2);
}

// A sound card unplugged and plugged in again, a peer program restarted: its ports go and come back,
// and the links are made again without anyone asking.
TEST (JackOutput, MakesItsLinksAgainWhenAPeerComesBack)
{
    PrivateJackServer server;
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_top_1" }, source), "");
    auto peer = std::make_unique<Peer> ("a3-test-peer", 1);
    const auto peerPort = peer->port (0);
    LinkMap map;
    map.jack["main_top_1"] = { peerPort };
    output.keepLinks (map);
    ASSERT_TRUE (pumpUntil ([&] { return peer->linked (0); }));

    peer.reset();
    EXPECT_TRUE (pumpUntil ([&] { return ! output.isPortConnected (0); }));
    peer = std::make_unique<Peer> ("a3-test-peer", 1);
    ASSERT_EQ (peer->port (0), peerPort);
    EXPECT_TRUE (pumpUntil ([&] { return peer->linked (0); })) << "the link came back with the port";
}

// A port mapped to no peer is unlinked, also from a link someone else made: the map owns the port's routing.
TEST (JackOutput, APortMappedToNoPeerIsUnlinked)
{
    PrivateJackServer server;
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_top_1", "main_top_2" }, source), "");
    Peer peer ("a3-test-peer", 2);
    jack_status_t status {};
    auto* hand = jack_client_open ("a3-test-hand", JackNoStartServer, &status);
    ASSERT_NE (hand, nullptr);
    ASSERT_EQ (jack_connect (hand, "a3-test-out:main_top_1", peer.port (0).c_str()), 0);

    LinkMap map;
    map.jack["main_top_1"] = {};
    map.jack["main_top_2"] = { peer.port (1) };
    output.keepLinks (map);
    EXPECT_TRUE (pumpUntil ([&] { return ! peer.linked (0) && peer.linked (1); }));
    jack_client_close (hand);
}

// The prepared block follows JACK's: the source is prepared again when the server's block size changes.
TEST (JackOutput, ABlockSizeChangePreparesTheSourceAgain)
{
    PrivateJackServer server;
    NEED_SERVER (server);
    JackOutput output;
    LevelSource source;
    ASSERT_EQ (output.open ("a3-test-out", { "main_top_1" }, source), "");
    jack_status_t status {};
    auto* hand = jack_client_open ("a3-test-hand", JackNoStartServer, &status);
    ASSERT_NE (hand, nullptr);
    ASSERT_EQ (jack_set_buffer_size (hand, 512), 0);
    EXPECT_TRUE (pumpUntil ([&] { return output.getBufferSize() == 512 && source.preparedBlock.load() == 512; }));
    EXPECT_TRUE (pumpUntil ([&] { return source.lastBlock.load() == 512; }));
    jack_client_close (hand);
}
