// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include "JackLinker.h"
#include "PortRenderer.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_events/juce_events.h>
#include <jack/jack.h>

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace a3::links
{
// Minimal JACK client with a fixed set of named output ports, and optionally
// input ports whose audio goes to an InputSink (StemDeck's recorder).
// JUCE's own JACK device mirrors the port count of the client it connects to
// (2 for a stereo card), so it cannot expose 4 x stereo or name a speaker's
// port; this one always does. StemDeck's decks and A3 Tunes' speakers use it
// (moved here from StemDeck, 2026-12-01).
class JackOutput : private juce::Timer,
                   private juce::AsyncUpdater
{
public:
    // Gets the input ports' audio, on the audio thread: must not block.
    struct InputSink
    {
        virtual ~InputSink() = default;
        virtual void inputBlock (const float* const* channels, int numChannels, int numSamples) = 0;
    };

    JackOutput() = default;
    ~JackOutput() override;

    // Opens the client, registers the ports and starts pulling audio from
    // `source`. Returns an error message, or an empty string on success.
    // Never starts a JACK server on its own, and connects nothing unless
    // keepLinks() is given a map. The source is prepared here (message thread)
    // and again from JACK's thread when the server's block size or rate changes.
    juce::String open (const juce::String& clientName, const juce::StringArray& portNames, juce::AudioSource& source,
                       const juce::StringArray& inputNames = {}, InputSink* inputSink = nullptr);
    void close();

    bool isRunning() const { return client != nullptr && ! serverShutDown.load(); }
    juce::String getClientName() const { return clientName; }
    double getSampleRate() const { return sampleRate.load(); }
    int getBufferSize() const { return (int) bufferSize.load(); }
    int getNumPorts() const { return (int) ports.size(); }
    int getNumConnectedPorts() const;
    // Output port `index` (in open()'s order) has a connection. Not on the audio thread.
    bool isPortConnected (int index) const;
    int getXrunCount() const { return xruns.load(); }
    // The graph's playback ports (physical inputs: a sound card's), in the graph's order; empty while
    // not running. Message thread.
    juce::StringArray playbackPorts() const;

    // Message thread, after open(). Makes the map's links now, again whenever a
    // port appears and every second, and removes the ones it made at close();
    // links somebody else made are left alone, except on a port the map names
    // (an empty peer list unlinks that port). An empty map links nothing.
    void keepLinks (LinkMap map);

private:
    // The linker's JACK graph calls belong on the message thread, never on
    // the JACK process or notification threads.
    void applyLinks();
    void reportMissingPeers();
    void timerCallback() override { applyLinks(); }
    void handleAsyncUpdate() override { applyLinks(); }
    static void portRegistrationCallback (jack_port_id_t port, int registered, void* arg);

    static int processCallback (jack_nframes_t numFrames, void* arg);
    static int bufferSizeCallback (jack_nframes_t numFrames, void* arg);
    static int sampleRateCallback (jack_nframes_t rate, void* arg);
    static int xrunCallback (void* arg);
    static void shutdownCallback (void* arg);

    jack_client_t* client = nullptr;
    std::vector<jack_port_t*> ports;
    std::vector<float*> channelPointers; // sized once, filled in the process callback
    PortRenderer renderer;
    std::vector<jack_port_t*> inputs;
    std::vector<const float*> inputPointers;
    InputSink* sink = nullptr;
    juce::AudioSource* source = nullptr;
    juce::String clientName;

    std::vector<std::string> inputPortNames;
    LinkMap linkMap;
    std::unique_ptr<JackLinker> linker;
    std::vector<std::string> reportedMissing;

    std::atomic<double> sampleRate { 0.0 };
    std::atomic<jack_nframes_t> bufferSize { 0 };
    std::atomic<int> xruns { 0 };
    std::atomic<bool> serverShutDown { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (JackOutput)
};
}
