/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* The link to the phones: a little web server in the plugin, on the home network (WiFi/LAN), no app needed.
 *   - GET /    the phone's page (web/phone.html): it plays the mix and has the controls
 *   - GET /ws  a WebSocket: the audio goes out in binary frames (16-bit stereo, ~10 ms each), a status line (JSON) a
 *              few times a second; the phone sends its controls and notes back as JSON
 * The QR code on the panel is the address (http://<this computer's address>:<port>/).
 * The audio thread only writes into a FIFO (push); one thread accepts the connections, one sends and reads.
 * Nothing leaves the home network. */
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

class PhoneLink
{
public:
    PhoneLink();
    ~PhoneLink();

    bool start();                       /* (from the message thread) listens on the first free port from 18370 */
    void stop();
    bool running() const { return port.load() > 0; }
    int getPort() const { return port.load(); }

    /* the addresses this computer has on the home network (the usual private ranges first), and the one chosen */
    juce::StringArray addresses() const;
    juce::String url(int addressIndex) const;

    /* from the audio thread: the phone's signal; never blocks */
    void push(const float *l, const float *r, int n, double rate);

    /* the status sent to the phones (JSON, set by the processor's timer) */
    void setStatus(const juce::String &json);
    /* one message to every phone now (JSON) */
    void broadcast(const juce::String &json);

    /* what the phones sent (JSON lines), taken on the message thread */
    std::vector<juce::String> takeCommands();

    int listeners() const { return numClients.load(); }
    float bufferedSeconds() const;

private:
    struct Client;
    class Acceptor;
    class Sender;
    friend class Acceptor;
    friend class Sender;
    void handleNew(std::unique_ptr<juce::StreamingSocket> s);
    void sendRound();

    std::unique_ptr<juce::StreamingSocket> listener;
    std::unique_ptr<Acceptor> acceptor;
    std::unique_ptr<Sender> sender;
    /* each new connection on its own worker: a browser opens spare connections that send nothing for a while,
       and one of them must not hold up the page or the WebSocket behind it */
    std::unique_ptr<juce::ThreadPool> pool;
    std::atomic<bool> accepting{ false };
    std::atomic<int> port{ 0 }, numClients{ 0 };

    std::mutex clientLock;
    std::vector<std::unique_ptr<Client>> clients;

    /* the FIFO: interleaved stereo at sendRate, 4 s */
    juce::AbstractFifo fifo{ 48000 * 8 };
    std::vector<float> ring = std::vector<float>((size_t)48000 * 8 * 2);
    std::atomic<int> sendRate{ 48000 };
    int decim = 1, decimPos = 0;
    float decimL = 0, decimR = 0;
    std::atomic<bool> pushing{ false };

    std::mutex textLock;
    juce::String status;
    std::vector<juce::String> outbox, inbox;
};

/* the WebSocket's handshake needs SHA-1 (JUCE has none) */
juce::String phoneLinkAcceptKey(const juce::String &clientKey);
