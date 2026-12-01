// SPDX-FileCopyrightText: 2026 Raphael Eismann
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <jack/jack.h>

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <optional>
#include <string>
#include <thread>

#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

// A jackd of the test's own: the dummy backend (no sound card), no realtime, a name no one else uses. The test
// process's JACK clients find it through JACK_DEFAULT_SERVER while it lives; the machine's audio (PipeWire, a
// running JACK) is never asked or touched. Without jackd on the machine, running() stays false and the test
// skips. Shared with the programs that use JackOutput (A3 Tunes includes it from here, no copy).
class PrivateJackServer
{
public:
    explicit PrivateJackServer (int playbackPorts = 8) : playback (playbackPorts)
    {
        static int count = 0;
        serverName = "a3-test-" + std::to_string ((long) ::getpid()) + "-" + std::to_string (++count);
        if (const char* before = std::getenv ("JACK_DEFAULT_SERVER"))
            previous = before;
        ::setenv ("JACK_DEFAULT_SERVER", serverName.c_str(), 1);
        ::setenv ("JACK_NO_START_SERVER", "1", 1);
        start();
    }

    ~PrivateJackServer()
    {
        stop();
        if (previous)
            ::setenv ("JACK_DEFAULT_SERVER", previous->c_str(), 1);
        else
            ::unsetenv ("JACK_DEFAULT_SERVER");
    }

    PrivateJackServer (const PrivateJackServer&) = delete;
    PrivateJackServer& operator= (const PrivateJackServer&) = delete;

    const std::string& name() const { return serverName; }
    bool running() const { return pid > 0; }

    // Starts it (again, under the same name) and waits until a client can open; false when it did not come up.
    bool start()
    {
        if (running())
            return true;
        const auto periods = std::to_string (period);
        const auto outs = std::to_string (playback);
        pid = ::fork();
        if (pid == 0)
        {
            const int quiet = ::open ("/dev/null", O_WRONLY);
            ::dup2 (quiet, 1);
            ::dup2 (quiet, 2);
            ::execlp ("jackd", "jackd", "--no-realtime", "-n", serverName.c_str(), "-d", "dummy", "-r", "44100",
                      "-p", periods.c_str(), "-P", outs.c_str(), "-C", "0", (char*) nullptr);
            ::_exit (127);
        }
        if (pid < 0 || ! waitUntilUp())
        {
            stop();
            return false;
        }
        return true;
    }

    // Ends it the way a crash or a restart of the audio system does: clients see their server go.
    void stop()
    {
        if (pid <= 0)
            return;
        ::kill (pid, SIGTERM);
        ::waitpid (pid, nullptr, 0);
        pid = -1;
    }

    static constexpr int period = 256;

private:
    bool waitUntilUp()
    {
        const auto until = std::chrono::steady_clock::now() + std::chrono::seconds (10);
        while (std::chrono::steady_clock::now() < until)
        {
            int status = 0;
            if (::waitpid (pid, &status, WNOHANG) == pid)   // jackd is not there or gave up
            {
                pid = -1;
                return false;
            }
            jack_status_t jackStatus {};
            if (auto* probe = jack_client_open ("a3-test-probe", JackNoStartServer, &jackStatus))
            {
                jack_client_close (probe);
                return true;
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (50));
        }
        return false;
    }

    const int playback;
    std::string serverName;
    std::optional<std::string> previous;
    pid_t pid = -1;
};
