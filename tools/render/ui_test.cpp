/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* The window's size kept, the state with the project (the notes too), the audio through, a phone for real: the page
 * served, the WebSocket's handshake, the status and the audio coming, a control and a note sent back; and the panel
 * checked: no part overlapping another, none off the panel.
 *   pk_ui_test                                                                                                   */
#include "../../src/PluginEditor.h"
#include <cstdio>
#include <cstdlib>

static int fails = 0;
static void check(bool ok, const char *what) { std::printf("  [%s] %s\n", ok ? " ok " : "FAIL", what); if (!ok) fails++; }

/* a phone, as small as it gets */
struct Phone {
    juce::StreamingSocket s;
    juce::MemoryBlock in;
    bool get(int port, const juce::String &req, juce::String &reply)
    {
        if (!s.connect("127.0.0.1", port, 2000)) return false;
        s.write(req.toRawUTF8(), (int)req.getNumBytesAsUTF8());
        char buf[4096];
        auto t0 = juce::Time::getMillisecondCounter();
        while (juce::Time::getMillisecondCounter() - t0 < 2000) {
            if (s.waitUntilReady(true, 100) != 1) continue;
            int n = s.read(buf, sizeof buf, false);
            if (n <= 0) break;
            in.append(buf, (size_t)n);
            if (in.toString().contains("\r\n\r\n") && !req.contains("Upgrade")) { if (in.toString().contains("</html>")) break; }
            if (req.contains("Upgrade") && in.toString().contains("\r\n\r\n")) break;
        }
        reply = in.toString();
        return true;
    }
    /* the frames that came (text and binary counted), for up to ms */
    void frames(int ms, int &texts, int &binaries, juce::String &lastText)
    {
        auto t0 = juce::Time::getMillisecondCounter();
        char buf[8192];
        while (juce::Time::getMillisecondCounter() - t0 < (juce::uint32)ms) {
            if (s.waitUntilReady(true, 20) == 1) { int n = s.read(buf, sizeof buf, false); if (n <= 0) break; in.append(buf, (size_t)n); }
            for (;;) {
                auto *d = (const juce::uint8 *)in.getData();
                size_t have = in.getSize();
                if (have < 2) break;
                size_t len = d[1] & 0x7f, pos = 2;
                if (len == 126) { if (have < 4) break; len = ((size_t)d[2] << 8) | d[3]; pos = 4; }
                if (have < pos + len) break;
                if ((d[0] & 0x0f) == 1) { texts++; lastText = juce::String::fromUTF8((const char *)d + pos, (int)len); }
                if ((d[0] & 0x0f) == 2) binaries++;
                in.removeSection(0, pos + len);
            }
        }
    }
    void sendText(const juce::String &t)
    {
        juce::MemoryOutputStream o;
        auto n = t.getNumBytesAsUTF8();
        o.writeByte((char)0x81); o.writeByte((char)(0x80 | n));
        const juce::uint8 mask[4] = { 0x12, 0x34, 0x56, 0x78 };
        o.write(mask, 4);
        for (size_t i = 0; i < n; i++) o.writeByte((char)(t.toRawUTF8()[i] ^ mask[i & 3]));
        s.write(o.getData(), (int)o.getDataSize());
    }
};

int main()
{
    setenv("SWTD_NO_FIT", "1", 1);
    setenv("STR34M1X_ADDRESS", "192.168.178.42", 1);
    juce::ScopedJuceInitialiser_GUI gui;
    const int W = pk_ui::Panel::W, H = pk_ui::Panel::H;
    check(phoneLinkAcceptKey("dGhlIHNhbXBsZSBub25jZQ==") == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=", "the WebSocket key (RFC 6455's example)");
    juce::MemoryBlock state;
    {
        PkProcessor proc;
        { PkEditor ed(proc); ed.setSize(W, H); }
        { PkEditor ed(proc); check(ed.getWidth() == W, "opened again: the size it was left at (100 %)"); }
        { PkEditor ed(proc); ed.setSize(W * 6 / 10, H * 6 / 10); }
        proc.setValue(P_PLATFORM, (float)PL_TIKTOK);
        proc.setValue(P_MONO, 1.0f);
        proc.notes = { { 12.5, "BASS" } };
        proc.getStateInformation(state);
    }
    {
        PkProcessor proc;
        proc.setStateInformation(state.getData(), (int)state.getSize());
        PkEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 6 / 10) <= 2, "a project loaded: its size (60 %)");
        check((int)proc.value(P_PLATFORM) == PL_TIKTOK && proc.value(P_MONO) > 0.5f, "a project loaded: its platform, MONO");
        check(proc.notes.size() == 1 && proc.notes[0].text == "BASS", "a project loaded: its notes");
        ed.setSize(W * 9 / 10, H * 9 / 10);
    }
    {
        PkProcessor proc;
        PkEditor ed(proc);
        check(std::abs(ed.getWidth() - W * 9 / 10) <= 2, "a new instance: the size last used (90 %)");
    }
    {
        /* the audio through untouched with everything off; mono works */
        PkProcessor proc;
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer midi;
        float diff = 0;
        for (int b = 0; b < 20; b++) {
            for (int i = 0; i < 512; i++) { float v = 0.3f * std::sin(0.05f * (float)(b * 512 + i)); buf.setSample(0, i, v); buf.setSample(1, i, -v * 0.5f); }
            juce::AudioBuffer<float> copy(buf);
            proc.processBlock(buf, midi);
            for (int c = 0; c < 2; c++) for (int i = 0; i < 512; i++) diff = std::max(diff, std::abs(buf.getSample(c, i) - copy.getSample(c, i)));
        }
        check(diff < 1e-6f, "everything off: the mix through untouched");
        auto layout = proc.getBusesLayout();
        layout.inputBuses.getReference(0) = juce::AudioChannelSet::mono();
        layout.outputBuses.getReference(0) = juce::AudioChannelSet::mono();
        check(proc.setBusesLayout(layout), "mono in, mono out");
    }
    {
        /* a phone, for real */
        PkProcessor proc;
        proc.prepareToPlay(48000.0, 480);
        proc.startLink();
        int port = proc.link.getPort();
        check(port >= 18370, "the link listens");
        check(proc.linkUrl() == "http://192.168.178.42:" + juce::String(port) + "/", "its address for the code");
        juce::String page;
        { Phone p; p.get(port, "GET / HTTP/1.1\r\nHost: x\r\n\r\n", page); }
        check(page.startsWith("HTTP/1.1 200") && page.contains("TAP TO LISTEN"), "the page served");
        Phone ph;
        juce::String hs;
        ph.get(port, "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", hs);
        check(hs.startsWith("HTTP/1.1 101") && hs.contains("s3pPLMBiTxaQ9kYGzzhZRbK+xOo="), "the WebSocket's handshake");
        ph.in.removeSection(0, (size_t)hs.indexOf("\r\n\r\n") + 4);
        juce::Thread::sleep(100);
        check(proc.link.listeners() == 1, "one phone listening");
        juce::AudioBuffer<float> buf(2, 480);
        juce::MidiBuffer midi;
        int texts = 0, bins = 0;
        juce::String last;
        for (int b = 0; b < 50; b++) {
            for (int i = 0; i < 480; i++) { buf.setSample(0, i, 0.2f); buf.setSample(1, i, 0.2f); }
            proc.processBlock(buf, midi);
            if (b % 5 == 0) proc.poll();
            ph.frames(10, texts, bins, last);
        }
        ph.frames(300, texts, bins, last);
        check(bins >= 20, "the audio coming");
        check(texts >= 1 && last.contains("\"listeners\": 1"), "the status coming");
        ph.sendText("{\"set\":\"platform\",\"v\":3}");
        ph.sendText("{\"note\":\"VOCAL\"}");
        juce::Thread::sleep(150);
        proc.poll();
        check((int)proc.value(P_PLATFORM) == PL_APPLE, "a control from the phone");
        check(proc.notes.size() == 1 && proc.notes[0].text == "VOCAL", "a note from the phone");
        ph.s.close();
        juce::Thread::sleep(200);
        for (int b = 0; b < 5; b++) { proc.processBlock(buf, midi); juce::Thread::sleep(20); }
        check(proc.link.listeners() == 0, "the phone gone");
    }
    {
        PkProcessor proc;
        PkEditor ed(proc);
        auto parts = ed.getPanel().parts();
        int bad = 0;
        for (size_t i = 0; i < parts.size(); i++) {
            auto &a = parts[i];
            if (!juce::Rectangle<float>(40, 30, (float)W - 80, (float)H - 60).contains(a.second)) { std::printf("    off the panel: %s\n", a.first.toRawUTF8()); bad++; }
            for (size_t j = i + 1; j < parts.size(); j++) {
                auto &b = parts[j];
                auto x = a.second.getIntersection(b.second);
                if (x.getWidth() > 0.5f && x.getHeight() > 0.5f) { std::printf("    overlap: %s / %s\n", a.first.toRawUTF8(), b.first.toRawUTF8()); bad++; }
            }
        }
        auto sections = ed.getPanel().zoomSections();
        for (auto &a : parts) {
            if (!(a.first.startsWith("knob") || a.first.startsWith("toggle") || a.first.startsWith("button") || a.first.startsWith("word"))) continue;
            bool in = false;
            for (auto &s : sections) if (s.area.contains(a.second)) in = true;
            if (!in) { std::printf("    outside its box: %s\n", a.first.toRawUTF8()); bad++; }
        }
        char t[120]; std::snprintf(t, sizeof t, "the panel: %d parts, none overlapping, all in place", (int)parts.size());
        check(bad == 0, t);
        check(sections.size() == 6, "six sections to zoom into");
    }
    std::printf(fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
