/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* STR34M1X's panel: a little studio transmitter in warm graphite powder coat, its own SWTD AUDIO colours: an ON AIR
 * lamp's orange, amber dot-matrix displays (Space Grotesk and JetBrains Mono, the logo's cloud in the orange).
 *   PHONE        the QR code on a small LCD (scan it: the phone plays the mix), the address, LIVE, NET, COPY
 *   LOUDNESS     a VU card in LU (0 = the platform's target), the readings (short-term, integrated, peak, what the
 *                platform does), RESET
 *   TRANSLATION  two LED ladders: BASS LOST (below a phone speaker) and MONO LOSS (gone when summed)
 *   LISTEN       SOURCE (MIX / REF) and MONO toggles, the PLATFORM knob, the SPEAKER SIM knob
 *   REFERENCE    LOAD / FROM TOP / CLEAR, its display, MATCH, TRIM
 *   NOTES        what the phones sent, each at its song position; COPY, CLEAR
 * Drawn at 1500 x 960 and scaled to the window. */
#pragma once
#include "TipsText.h"
#include "PluginProcessor.h"
#include "SectionZoom.h"
#include "../common/SwtdPicture.h"

namespace pk_ui {

struct Fonts {
    juce::Typeface::Ptr regular, bold, mono;
    static Fonts &get();
    static void release();
    juce::Font label(float h) const;
    juce::Font heavy(float h) const;
    juce::Font code(float h) const;
};

struct UiResources {
    UiResources() = default;
    ~UiResources();
};

class Panel;
using P2 = juce::Point<float>;

/* a control bound to a parameter; a right click opens the host's menu for it (MIDI learn, automation ...) */
class Control : public juce::Component
{
public:
    Control(Panel &p, int pr);
    float value() const;
    float hi() const;
    void setValue(float v);
    void begin();
    void end();
    bool changed();
    const int param;
protected:
    bool hostMenu(const juce::MouseEvent &e);
    bool menuClick = false;
    Panel &panel;
    float drawn = -100.0f;
};

class Knob : public Control
{
public:
    enum Kind { MAIN, BIG, SMALL };
    Knob(Panel &p, int pr, Kind k, juce::uint32 v);
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseDrag(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
    void mouseDoubleClick(const juce::MouseEvent &) override;
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
    float diameter() const;
    Kind kind;
    juce::uint32 variant;
    float wear = 0.3f;
private:
    float startV = 0;
};

/* a chrome toggle switch (traced): up is 0, down is 1; a click flips it */
class Toggle : public Control
{
public:
    Toggle(Panel &p, int pr, int v, float size) : Control(p, pr), K(size), variant(v) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override { menuClick = false; }
    const float K;                        /* drawn this many times its 40 x 54 units */
private:
    int variant;
};

class HwButton : public juce::Component
{
public:
    HwButton(float d, juce::uint32 v) : capD(d), variant(v) {}
    std::function<void()> onPress;
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override;
    void mouseUp(const juce::MouseEvent &) override;
private:
    float capD;
    juce::uint32 variant;
    bool down = false;
};

/* a dot-matrix display, amber */
class Display : public juce::Component
{
public:
    Display(int c, int r) : cols(c), rows(r) {}
    void paint(juce::Graphics &) override;
    void mouseDown(const juce::MouseEvent &) override { if (onClick) onClick(); }
    void set(const juce::StringArray &lines);
    std::function<void()> onClick;
    const int cols, rows;
    juce::StringArray text;
};

/* the QR code on a little reflective LCD (dark modules on its grey-green glass: what a phone camera reads best) */
class QrScreen : public juce::Component
{
public:
    void paint(juce::Graphics &) override;
    void setUrl(const juce::String &u);
    juce::String url;
private:
    std::vector<std::vector<bool>> modules;
};

/* the loudness meter: the card, the needle, the glass */
class Meter : public juce::Component
{
public:
    Meter() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    float lu = -40.0f;           /* relative to the target */
private:
    juce::Image face;
};

/* an LED ladder: ten LEDs, 10 .. 100 %; cyan, amber above 'warn' */
class Ladder : public juce::Component
{
public:
    Ladder() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    float v = 0.0f, warn = 0.5f;
    static constexpr int N = 10;
};

class Light : public juce::Component
{
public:
    Light(juce::Colour c, float r) : colour(c), radius(r) { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    std::function<float()> level;
    float shown = -1.0f;
    juce::Colour colour;
    float radius;
};

/* a line of print that changes (the address) */
class Line : public juce::Component
{
public:
    Line() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    juce::String text;
    juce::Colour colour;
};

/* the notes: a dark glass with the last ones, newest at the bottom */
class NotesView : public juce::Component
{
public:
    NotesView() { setInterceptsMouseClicks(false, false); }
    void paint(juce::Graphics &) override;
    std::vector<std::pair<juce::String, juce::String>> lines;
    static constexpr int ROWS = 5;
};

struct Box { juce::String name; juce::Rectangle<float> area, tab; };

class Panel : public juce::Component, private juce::Timer
{
public:
    explicit Panel(PkProcessor &p);
    ~Panel() override;
    void paint(juce::Graphics &) override;
    void touched(int index);
    void message(const juce::String &m);
    void refresh() { timerCallback(); }
    static std::function<juce::uint32()> clock;
    static juce::uint32 now() { return clock ? clock() : juce::Time::getMillisecondCounter(); }
    PkProcessor &proc;
    static constexpr int W = 1500, H = 960;
    std::vector<szoom::Section> zoomSections() const;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> parts() const { return placed; }
    juce::String labelFor(juce::Component *c) const;

private:
    struct Word { juce::String text; juce::Rectangle<float> r; juce::Justification j; };
    void timerCallback() override;
    void build();
    void paintBackground(juce::Graphics &g);
    Knob *knob(int param, Knob::Kind k, P2 c, const juce::String &label, const juce::StringArray &positions = {});
    Toggle *toggle(int param, P2 c, float size, const juce::String &label, const juce::String &up, const juce::String &down);
    HwButton *button(P2 c, float d, const juce::String &label);
    Light *light(P2 c, float r, juce::Colour col);
    void box(const juce::String &name, juce::Rectangle<float> a);
    void print(const juce::String &t, juce::Rectangle<float> r, float h, int font, juce::Colour c,
               juce::Justification j = juce::Justification::centred);
    void loadReference();
    void updateDisplays();

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Control *> controls;
    std::vector<Light *> lights;
    std::vector<Box> boxes;
    struct Print { juce::String text; juce::Rectangle<float> r; float h; int font; juce::Justification j; juce::Colour c; };
    std::vector<Print> prints;
    std::vector<Word> words;
    struct Scale { P2 c; float r; int count; bool numbers; };
    std::vector<Scale> scales;
    std::vector<std::pair<juce::String, juce::Rectangle<float>>> placed;
    std::map<juce::Component *, juce::String> labels;
    Display display{ 22, 2 }, readout{ 22, 2 }, refDisplay{ 18, 2 };
    QrScreen qr;
    Meter meter;
    Ladder bass, mono;
    Line address;
    NotesView notesView;
    int lastTouched = -1;
    juce::uint32 touchedAt = 0, messageAt = 0;
    juce::String msg;
    float needle = -40.0f;
    std::unique_ptr<juce::FileChooser> chooser;
};

} // namespace pk_ui

class PkEditor : public juce::AudioProcessorEditor
{
public:
    explicit PkEditor(PkProcessor &);
    ~PkEditor() override;
    void resized() override;
    void paint(juce::Graphics &g) override { g.fillAll(juce::Colour(0xff050606)); }
    pk_ui::Panel &getPanel() { return panel; }
private:
    PkProcessor &proc;
    juce::SharedResourcePointer<pk_ui::UiResources> resources;
    pk_ui::Panel panel;
    szoom::Driver zoom{ *this, panel, (float)pk_ui::Panel::W, (float)pk_ui::Panel::H, juce::Colour(0xffff6a3d), juce::Colour(0xfff2ebe4) };
    bool ready = false;
    swtd::Tips tips { this, "str34m1x", kTips };
    swtd::HelpButton help { "str34m1x" };
    swtd::SoftWindow softWindow{*this};          /* Windows: drawn in software (SwtdPicture.h) */
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PkEditor)
};
