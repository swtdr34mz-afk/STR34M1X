/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
#include "PluginEditor.h"
#include "BinaryData.h"
#include "Art.h"
#include "Metal.h"
#include "qrcodegen.hpp"
#include <cmath>

using namespace pk_ui;
using juce::Colour;

#ifndef JucePlugin_VersionString
#define JucePlugin_VersionString "0.0.0"
#endif

namespace {
constexpr float PI = 3.14159265f;
/* STR34M1X's own colours (each SWTD AUDIO tool has its own): an ON AIR lamp's orange on warm graphite, amber displays */
const Colour CYAN(0xffff6a3d), TEXT(0xfff2ebe4), MUTED(0xff9a8f86), RED(0xffff3a2a), AMBER(0xffff3a2a), FACE(0xff1b1a18),
    LIT(0xffffd9b0), DOT_OFF(0xff1f0d06), GLASS_A(0xff160803), GLASS_B(0xff060201), LADDER(0xffffc04d);
constexpr float ART = 2.0f;
const juce::Rectangle<float> ENC(28, 22, 1444, 916);
constexpr float BEVEL = 14.0f, ENC_R = 36.0f;
/* the boxes */
constexpr float A_Y = 214, A_B = 640, B_Y = 684, B_B = 872;
constexpr float PH_X0 = 62, PH_X1 = 422, LO_X0 = 446, LO_X1 = 826, TR_X0 = 850, TR_X1 = 1070, LI_X0 = 1094, LI_X1 = 1438;
constexpr float RF_X0 = 62, RF_X1 = 740, NO_X0 = 764, NO_X1 = 1438;
const juce::Rectangle<float> QR_R(107, 246, 270, 270), VU_R(470, 250, 332, 186), READ_R(470, 470, 332, 70),
    DISP_R(1010, 54, 400, 78), REFD_R(304, 738, 226, 62), NOTES_R(792, 712, 540, 136);
inline float mid(float a, float b) { return (a + b) * 0.5f; }

struct Glyph { char c; juce::uint8 rows[7]; };
const Glyph GLYPHS[] = {
    { '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } }, { '2', { 14, 17, 1, 2, 4, 8, 31 } },
    { '3', { 31, 2, 4, 2, 1, 17, 14 } }, { '4', { 2, 6, 10, 18, 31, 2, 2 } }, { '5', { 31, 16, 30, 1, 1, 17, 14 } },
    { '6', { 6, 8, 16, 30, 17, 17, 14 } }, { '7', { 31, 1, 2, 4, 8, 8, 8 } }, { '8', { 14, 17, 17, 14, 17, 17, 14 } },
    { '9', { 14, 17, 17, 15, 1, 2, 12 } }, { 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'B', { 30, 17, 17, 30, 17, 17, 30 } },
    { 'C', { 14, 17, 16, 16, 16, 17, 14 } }, { 'D', { 28, 18, 17, 17, 17, 18, 28 } }, { 'E', { 31, 16, 16, 30, 16, 16, 31 } },
    { 'F', { 31, 16, 16, 30, 16, 16, 16 } }, { 'G', { 14, 17, 16, 23, 17, 17, 15 } }, { 'H', { 17, 17, 17, 31, 17, 17, 17 } },
    { 'I', { 14, 4, 4, 4, 4, 4, 14 } }, { 'J', { 7, 2, 2, 2, 2, 18, 12 } }, { 'K', { 17, 18, 20, 24, 20, 18, 17 } },
    { 'L', { 16, 16, 16, 16, 16, 16, 31 } }, { 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 17, 25, 21, 19, 17, 17 } },
    { 'O', { 14, 17, 17, 17, 17, 17, 14 } }, { 'P', { 30, 17, 17, 30, 16, 16, 16 } }, { 'Q', { 14, 17, 17, 17, 21, 18, 13 } },
    { 'R', { 30, 17, 17, 30, 20, 18, 17 } }, { 'S', { 15, 16, 16, 14, 1, 1, 30 } }, { 'T', { 31, 4, 4, 4, 4, 4, 4 } },
    { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'V', { 17, 17, 17, 17, 17, 10, 4 } }, { 'W', { 17, 17, 17, 21, 21, 21, 10 } },
    { 'X', { 17, 17, 10, 4, 10, 17, 17 } }, { 'Y', { 17, 17, 17, 10, 4, 4, 4 } }, { 'Z', { 31, 1, 2, 4, 8, 16, 31 } },
    { '-', { 0, 0, 0, 31, 0, 0, 0 } }, { '.', { 0, 0, 0, 0, 0, 12, 12 } }, { ':', { 0, 12, 12, 0, 12, 12, 0 } },
    { '/', { 0, 1, 2, 4, 8, 16, 0 } }, { '%', { 24, 25, 2, 4, 8, 19, 3 } }, { '+', { 0, 4, 4, 31, 4, 4, 0 } },
    { '#', { 10, 10, 31, 10, 31, 10, 10 } }, { '>', { 8, 4, 2, 1, 2, 4, 8 } }, { '<', { 2, 4, 8, 16, 8, 4, 2 } },
    { '!', { 4, 4, 4, 4, 4, 0, 4 } }, { '?', { 14, 17, 1, 2, 4, 0, 4 } }, { '\'', { 12, 4, 8, 0, 0, 0, 0 } },
    { '(', { 2, 4, 8, 8, 8, 4, 2 } }, { ')', { 8, 4, 2, 2, 2, 4, 8 } }, { '*', { 0, 4, 21, 14, 21, 4, 0 } },
    { '=', { 0, 0, 31, 0, 31, 0, 0 } }, { '_', { 0, 0, 0, 0, 0, 0, 31 } }, { '&', { 12, 18, 20, 8, 21, 18, 13 } },
};
const juce::uint8 *glyph(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    for (auto &g : GLYPHS) if (g.c == c) return g.rows;
    return nullptr;
}

juce::Image logoPrint()
{
    auto src = juce::ImageFileFormat::loadFrom(BinaryData::logo_jpg, (size_t)BinaryData::logo_jpgSize);
    if (!src.isValid()) return {};
    juce::Image out(juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
    juce::Image::BitmapData s(src, juce::Image::BitmapData::readOnly), d(out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < src.getHeight(); y++)
        for (int x = 0; x < src.getWidth(); x++) {
            auto c = s.getPixelColour(x, y);
            float l = juce::jmax(c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue());
            float cr = juce::jmax(0.0f, l - c.getFloatRed());
            float a = 0.85f * juce::jlimit(0.0f, 1.0f, (l - 0.1f) * 1.1f) * (0.35f + 0.65f * juce::jlimit(0.0f, 1.0f, cr * 3.0f + 0.2f));
            d.setPixelColour(x, y, CYAN.withAlpha(a));
        }
    return out;
}
} // namespace

/* ------------------------------------------------------------------------------------ fonts --- */
static Fonts *fonts = nullptr;
Fonts &Fonts::get()
{
    if (fonts == nullptr) {
        fonts = new Fonts();
        fonts->regular = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskMedium_ttf, BinaryData::SpaceGroteskMedium_ttfSize);
        fonts->bold = juce::Typeface::createSystemTypefaceFor(BinaryData::SpaceGroteskBold_ttf, BinaryData::SpaceGroteskBold_ttfSize);
        fonts->mono = juce::Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoBold_ttf, BinaryData::JetBrainsMonoBold_ttfSize);
    }
    return *fonts;
}
void Fonts::release() { delete fonts; fonts = nullptr; }
void releaseBackground();
UiResources::~UiResources() { Fonts::release(); sr_art::releaseCaches(); sr_metal::release(); releaseBackground(); }
juce::Font Fonts::label(float h) const { return juce::Font(juce::FontOptions(regular).withHeight(h)); }
juce::Font Fonts::heavy(float h) const { return juce::Font(juce::FontOptions(bold).withHeight(h)); }
juce::Font Fonts::code(float h) const { return juce::Font(juce::FontOptions(mono).withHeight(h)); }

/* ---------------------------------------------------------------------------------- control --- */
Control::Control(Panel &p, int pr) : param(pr), panel(p) {}
float Control::value() const { return panel.proc.value(param); }
float Control::hi() const { return pk_param_max(param); }
void Control::setValue(float v)
{
    auto *p = panel.proc.param(param);
    p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(0.0f, hi(), v)));
    panel.touched(param);
}
bool Control::hostMenu(const juce::MouseEvent &e)
{
    menuClick = e.mods.isPopupMenu();
    if (!menuClick) return false;
    if (auto *ed = findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto *host = ed->getHostContext())
            if (auto menu = host->getContextMenuForParameter(panel.proc.param(param)))
                menu->showNativeMenu(ed->getMouseXYRelative());
    return true;
}
void Control::begin() { panel.proc.param(param)->beginChangeGesture(); panel.touched(param); }
void Control::end() { panel.proc.param(param)->endChangeGesture(); }
bool Control::changed()
{
    float v = value();
    if (std::abs(v - drawn) < 1e-6f) return false;
    drawn = v;
    return true;
}

/* ------------------------------------------------------------------------------------- knob --- */
Knob::Knob(Panel &p, int pr, Kind k, juce::uint32 v) : Control(p, pr), kind(k), variant(v) {}
float Knob::diameter() const { return kind == MAIN ? 62.0f : kind == BIG ? 82.0f : 44.0f; }

void Knob::paint(juce::Graphics &g)
{
    const float R = diameter() * 0.5f, Hk = 0.62f * R;
    auto img = sr_metal::knob(R, (int)(variant & 0x7fff), wear, FACE, ART);
    g.setOpacity(1.0f);
    g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    const float cxx = R + 14.0f, cyy = R + Hk * 0.5f + 6.0f - Hk * 0.5f;
    float norm = value() / std::max(0.001f, hi());
    float a = -0.75f * PI + 1.5f * PI * norm;
    float s = std::sin(a), co = -std::cos(a);
    float w = juce::jmax(1.6f, R * 0.085f);
    P2 p0(cxx + s * R * 0.2f, cyy + co * R * 0.2f), p1(cxx + s * R * 0.78f, cyy + co * R * 0.78f);
    g.setColour(Colour(0xe0000000)); g.drawLine(p0.x, p0.y - 0.5f, p1.x, p1.y - 0.5f, w + 1.2f);
    g.setColour(Colour(0x30ffffff)); g.drawLine(p0.x, p0.y + 0.8f, p1.x, p1.y + 0.8f, w * 0.6f);
    Colour paintC = TEXT.interpolatedWith(Colour(0xffbcd4d6), wear * 0.5f);
    juce::Random rnd((juce::int64)variant);
    const int segs = 8;
    for (int i = 0; i < segs; i++) {
        float t0 = (float)i / segs, t1 = (float)(i + 1) / segs;
        float worn = wear * rnd.nextFloat();
        g.setColour(paintC.withAlpha(juce::jlimit(0.25f, 1.0f, 0.97f - worn * 0.75f)));
        g.drawLine(p0.x + (p1.x - p0.x) * t0, p0.y + (p1.y - p0.y) * t0, p0.x + (p1.x - p0.x) * t1, p0.y + (p1.y - p0.y) * t1, w * 0.72f);
    }
}
void Knob::mouseDown(const juce::MouseEvent &e) { if (hostMenu(e)) return; startV = value(); begin(); }
void Knob::mouseDrag(const juce::MouseEvent &e)
{
    if (menuClick || e.mods.isPopupMenu()) return;
    float range = hi();
    bool choice = pk_param_info(param)->kind == PK_CHOICE;
    float sens = choice ? juce::jmax(60.0f, 24.0f * range) : (e.mods.isShiftDown() ? 900.0f : 220.0f);
    float v = startV - (float)e.getDistanceFromDragStartY() / sens * range;
    if (choice) v = std::round(v);
    setValue(v);
}
void Knob::mouseUp(const juce::MouseEvent &) { if (!menuClick) end(); menuClick = false; }
void Knob::mouseDoubleClick(const juce::MouseEvent &e)
{
    if (e.mods.isPopupMenu()) return;
    begin(); setValue(panel.proc.param(param)->convertFrom0to1(panel.proc.param(param)->getDefaultValue())); end();
}
void Knob::mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w)
{
    float step = pk_param_info(param)->kind == PK_CHOICE ? (w.deltaY > 0 ? 1.0f : -1.0f) : w.deltaY * 0.05f * hi();
    begin(); setValue(value() + step); end();
}

/* ----------------------------------------------------------------------------------- toggle --- */
void Toggle::paint(juce::Graphics &g)
{
    auto img = sr_metal::toggle(value() > 0.5f ? 1 : 0, 2, variant, FACE, ART * K);
    g.setOpacity(1.0f);
    g.drawImage(img, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}
void Toggle::mouseDown(const juce::MouseEvent &e)
{
    if (hostMenu(e)) return;
    begin(); setValue(value() > 0.5f ? 0.0f : 1.0f); end();
    repaint();
}

/* --------------------------------------------------------------------------------- HwButton --- */
void HwButton::paint(juce::Graphics &g)
{
    auto c = getLocalBounds().toFloat().getCentre();
    float size = capD + 18.0f;
    auto img = sr_art::buttonCap(capD, getPosition().toFloat() + c, variant, ART);
    auto r = juce::Rectangle<float>(c.x - size * 0.5f, c.y - size * 0.5f + (down ? 0.7f : 0.0f), size, size);
    g.setOpacity(1.0f); g.drawImage(img, r, juce::RectanglePlacement::stretchToFit);
    if (down) { g.setColour(Colour(0x30000000)); g.fillEllipse(c.x - capD * 0.5f, c.y - capD * 0.5f + 0.7f, capD, capD); }
}
void HwButton::mouseDown(const juce::MouseEvent &) { down = true; repaint(); if (onPress) onPress(); }
void HwButton::mouseUp(const juce::MouseEvent &) { down = false; repaint(); }

/* ---------------------------------------------------------------------------------- display --- */
void Display::set(const juce::StringArray &lines)
{
    juce::StringArray t;
    for (int i = 0; i < rows; i++) t.add(lines[i].toUpperCase().substring(0, cols));
    if (t != text) { text = t; repaint(); }
}
void Display::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0xff010202)); g.fillRoundedRectangle(r, 3.0f);
    auto in = r.reduced(4.0f);
    juce::ColourGradient gl(GLASS_A, in.getX(), in.getY(), GLASS_B, in.getRight(), in.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(in, 2.0f);
    float pitch = std::min((in.getWidth() - 12.0f) / (float)(cols * 6 - 1), (in.getHeight() - 12.0f) / (float)(rows * 8 - 1));
    float ox = in.getX() + (in.getWidth() - pitch * (float)(cols * 6 - 1)) * 0.5f;
    float oy = in.getY() + (in.getHeight() - pitch * (float)(rows * 8 - 1)) * 0.5f;
    float dot = pitch * 0.8f;
    for (int line = 0; line < rows; line++) {
        auto t = text[line];
        for (int ch = 0; ch < cols; ch++) {
            char c = ch < t.length() ? (char)t[ch] : ' ';
            auto *gl7 = glyph(c);
            for (int y = 0; y < 7; y++)
                for (int x = 0; x < 5; x++) {
                    bool on = gl7 && ((gl7[y] >> (4 - x)) & 1);
                    float px = ox + pitch * (float)(ch * 6 + x), py = oy + pitch * (float)(line * 8 + y);
                    if (on) {
                        g.setColour(CYAN.withAlpha(0.15f)); g.fillEllipse(px - dot * 0.5f, py - dot * 0.5f, dot * 2.0f, dot * 2.0f);
                        g.setColour(LIT); g.fillEllipse(px, py, dot, dot);
                    } else {
                        g.setColour(DOT_OFF); g.fillEllipse(px, py, dot, dot);
                    }
                }
        }
    }
    juce::Path refl;
    refl.startNewSubPath(in.getX(), in.getY());
    refl.lineTo(in.getX() + in.getWidth() * 0.36f, in.getY());
    refl.lineTo(in.getX() + in.getWidth() * 0.2f, in.getBottom());
    refl.lineTo(in.getX(), in.getBottom());
    refl.closeSubPath();
    g.setColour(Colour(0x0affffff)); g.fillPath(refl);
    g.setColour(Colour(0x1effffff)); g.drawHorizontalLine((int)in.getY() + 1, in.getX() + 4, in.getRight() - 4);
}

/* ----------------------------------------------------------------------------------- the QR --- */
void QrScreen::setUrl(const juce::String &u)
{
    if (u == url) return;
    url = u;
    modules.clear();
    if (url.isNotEmpty()) {
        auto q = qrcodegen::QrCode::encodeText(url.toRawUTF8(), qrcodegen::QrCode::Ecc::MEDIUM);
        modules.assign((size_t)q.getSize(), std::vector<bool>((size_t)q.getSize()));
        for (int y = 0; y < q.getSize(); y++)
            for (int x = 0; x < q.getSize(); x++) modules[(size_t)y][(size_t)x] = q.getModule(x, y);
    }
    repaint();
}
void QrScreen::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    /* the LCD's glass: pale grey-green, lit a little from the top left, dark at its rim */
    juce::ColourGradient gl(Colour(0xffdfe8e2), r.getX(), r.getY(), Colour(0xffb9c8c0), r.getRight(), r.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(r, 4.0f);
    g.setColour(Colour(0x30000000)); g.drawRoundedRectangle(r.reduced(1.0f), 4.0f, 2.0f);
    juce::Random rn(0x9A3Eu);
    if (modules.empty()) {
        g.setColour(Colour(0xff1c2a26));
        g.setFont(Fonts::get().code(17.0f));
        g.drawFittedText("NO NETWORK\nCONNECT THIS COMPUTER\nTO YOUR WIFI / LAN", r.reduced(20).toNearestInt(), juce::Justification::centred, 4);
    } else {
        const int n = (int)modules.size(), quiet = 3;
        float cell = juce::jmin(r.getWidth(), r.getHeight()) / (float)(n + quiet * 2);
        float ox = r.getCentreX() - cell * n * 0.5f, oy = r.getCentreY() - cell * n * 0.5f;
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
                if (modules[(size_t)y][(size_t)x]) {
                    /* the LCD's segments: nearly black, each with its faint shadow on the glass behind */
                    auto c = juce::Rectangle<float>(ox + x * cell, oy + y * cell, cell, cell);
                    g.setColour(Colour(0x22000000)); g.fillRect(c.translated(0.8f, 1.0f));
                    g.setColour(Colour(0xff0f1714).withAlpha(0.93f + 0.07f * rn.nextFloat())); g.fillRect(c.reduced(0.15f));
                }
    }
    /* the lamp in the glass: only its top left corner, faint (the code must stay readable) */
    juce::Path band;
    band.startNewSubPath(r.getX(), r.getY());
    band.lineTo(r.getX() + r.getWidth() * 0.3f, r.getY());
    band.lineTo(r.getX(), r.getY() + r.getHeight() * 0.3f);
    band.closeSubPath();
    juce::ColourGradient bg(Colour(0x38ffffff), r.getX(), r.getY(), Colour(0x00ffffff), r.getX() + r.getWidth() * 0.16f, r.getY() + r.getHeight() * 0.16f, false);
    g.setGradientFill(bg); g.fillPath(band);
}

/* ---------------------------------------------------------------------------------- the meter --- */
void Meter::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    if (!face.isValid() || face.getWidth() != (int)std::ceil(r.getWidth() * ART))
        face = sr_art::vuFaceLU(r.getWidth(), r.getHeight(), ART, 0x7A11u);
    g.setOpacity(1.0f); g.drawImage(face, r, juce::RectanglePlacement::stretchToFit);
    sr_art::vuNeedle(g, r, sr_art::luPos(lu));
    sr_art::vuGlass(g, r, 0x51A5u);
}

/* ---------------------------------------------------------------------------------- the ladder --- */
void Ladder::paint(juce::Graphics &g)
{
    const float pitch = 17.0f, w = 11.0f, h = 18.0f;
    float x0 = ((float)getWidth() - pitch * (float)(N - 1)) * 0.5f, cy = (float)getHeight() * 0.5f;
    for (int i = 0; i < N; i++) {
        float x = x0 + pitch * (float)i, step = (float)(i + 1) / (float)N;
        bool on = v >= step - 0.05f;
        Colour col = step > warn + 0.01f ? AMBER : LADDER;
        juce::Rectangle<float> led(x - w * 0.5f, cy - h * 0.5f, w, h);
        if (on)
            for (int k = 4; k >= 1; k--) { g.setColour(col.withAlpha(0.07f)); g.fillRoundedRectangle(led.expanded((float)k * 2.2f), 3.0f + (float)k); }
        Colour off = col.withMultipliedBrightness(0.22f).withMultipliedSaturation(0.8f);
        juce::ColourGradient lg(on ? Colour(0xffeaffff).interpolatedWith(col, 0.35f) : off.brighter(0.2f), led.getCentreX(), led.getY() + 3,
                                on ? col : off.darker(0.5f), led.getCentreX(), led.getBottom(), false);
        g.setGradientFill(lg); g.fillRoundedRectangle(led, 1.6f);
        g.setColour(Colour(0x50ffffff)); g.fillRoundedRectangle(led.withHeight(h * 0.3f).reduced(1.5f, 1.0f), 1.0f);
        g.setColour(Colour(0xc0000000)); g.drawRoundedRectangle(led.expanded(0.8f), 2.0f, 1.0f);
    }
}

/* ------------------------------------------------------------------------------------ light --- */
void Light::paint(juce::Graphics &g)
{
    auto c = getLocalBounds().toFloat().getCentre();
    float v = juce::jmax(0.0f, shown);
    Colour col = v > 1.0f ? RED : colour;
    float r = radius;
    g.setColour(Colour(0x80000000)); g.fillEllipse(c.x - r * 1.75f + 1.5f, c.y - r * 1.75f + 2.5f, r * 3.5f, r * 3.5f);
    juce::ColourGradient bz(Colour(0xffe9ecee), c.x - r, c.y - r * 1.4f, Colour(0xff2d3033), c.x + r, c.y + r * 1.4f, false);
    bz.addColour(0.5, Colour(0xff8a8e92));
    g.setGradientFill(bz); g.fillEllipse(c.x - r * 1.7f, c.y - r * 1.7f, r * 3.4f, r * 3.4f);
    g.setColour(Colour(0xff080909)); g.fillEllipse(c.x - r * 1.18f, c.y - r * 1.18f, r * 2.36f, r * 2.36f);
    sr_art::led(g, c, r, juce::jmin(1.0f, v), col);
    if (v > 0.02f) {
        juce::ColourGradient glow(col.withAlpha(0.22f * juce::jmin(1.0f, v)), c.x, c.y, col.withAlpha(0.0f), c.x + r * 5.5f, c.y, true);
        g.setGradientFill(glow); g.fillEllipse(c.x - r * 5.5f, c.y - r * 5.5f, r * 11.0f, r * 11.0f);
    }
}

void Line::paint(juce::Graphics &g)
{
    g.setFont(Fonts::get().code(16.5f));
    g.setColour(colour);
    g.drawFittedText(text, getLocalBounds(), juce::Justification::centred, 1, 0.7f);
}

void NotesView::paint(juce::Graphics &g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour(Colour(0xff010202)); g.fillRoundedRectangle(r, 4.0f);
    auto in = r.reduced(4.0f);
    juce::ColourGradient gl(GLASS_A, in.getX(), in.getY(), GLASS_B, in.getRight(), in.getBottom(), false);
    g.setGradientFill(gl); g.fillRoundedRectangle(in, 3.0f);
    auto &F = Fonts::get();
    const float lh = (in.getHeight() - 12.0f) / (float)ROWS;
    if (lines.empty()) {
        g.setFont(F.code(15.0f)); g.setColour(MUTED);
        g.drawFittedText("NO NOTES YET - TAP NOTE ON THE PHONE WHILE YOU LISTEN.\nEACH ONE LANDS HERE AT ITS SONG POSITION.",
                         in.reduced(14, 8).toNearestInt(), juce::Justification::centredLeft, 3);
    }
    int first = juce::jmax(0, (int)lines.size() - ROWS);
    for (int i = first; i < (int)lines.size(); i++) {
        float y = in.getY() + 6.0f + lh * (float)(i - first);
        g.setFont(F.code(16.0f)); g.setColour(CYAN.withAlpha(0.9f));
        g.drawText(lines[(size_t)i].first, juce::Rectangle<float>(in.getX() + 14, y, 90, lh), juce::Justification::centredLeft);
        g.setColour(LIT);
        g.drawText(lines[(size_t)i].second, juce::Rectangle<float>(in.getX() + 110, y, in.getWidth() - 124, lh), juce::Justification::centredLeft, true);
    }
    juce::Path refl;
    refl.startNewSubPath(in.getX(), in.getY());
    refl.lineTo(in.getX() + in.getWidth() * 0.25f, in.getY());
    refl.lineTo(in.getX() + in.getWidth() * 0.12f, in.getBottom());
    refl.lineTo(in.getX(), in.getBottom());
    refl.closeSubPath();
    g.setColour(Colour(0x08ffffff)); g.fillPath(refl);
}

/* ------------------------------------------------------------------------------------ panel --- */
std::function<juce::uint32()> Panel::clock;

Panel::Panel(PkProcessor &p) : proc(p)
{
    setSize(W, H);
    build();
    startTimerHz(30);
}
Panel::~Panel() { stopTimer(); }

void Panel::touched(int i) { lastTouched = i; touchedAt = Panel::now(); }
void Panel::message(const juce::String &m) { msg = m; messageAt = Panel::now(); }

void Panel::print(const juce::String &t, juce::Rectangle<float> r, float h, int font, Colour c, juce::Justification j)
{
    prints.push_back({ t, r, h, font, j, c });
    placed.push_back({ "print " + t, r });
}

Knob *Panel::knob(int pr, Knob::Kind k, P2 c, const juce::String &label, const juce::StringArray &positions)
{
    juce::uint32 v = (juce::uint32)((int)(c.x * 7.0f + c.y * 13.0f) * 2654435761u) ^ 0x5A11u;
    auto *kn = new Knob(*this, pr, k, v);
    owned.emplace_back(kn); controls.push_back(kn); addAndMakeVisible(kn);
    float d = kn->diameter(), R = d * 0.5f, Hk = 0.62f * R;
    kn->wear = juce::jlimit(0.05f, 1.0f, 0.15f + 0.45f * (float)((v >> 9) & 255) / 255.0f + (c.y > 600.0f ? 0.2f : 0.0f));
    kn->setBounds(juce::Rectangle<float>(c.x - R - 14.0f, c.y - R - Hk * 0.5f - 6.0f, 2.0f * R + 34.0f, 2.0f * R + Hk * 0.5f + 26.0f).toNearestInt());
    const pk_param_t *info = pk_param_info(pr);
    int count = info->kind == PK_CHOICE ? info->count : k == Knob::SMALL ? 9 : 11;
    scales.push_back({ c, R + (k == Knob::SMALL ? 6.0f : 8.0f), count, false });
    juce::Rectangle<float> lr = k == Knob::SMALL ? juce::Rectangle<float>(c.x - 40, c.y - R - 34, 80, 20)
                                                 : juce::Rectangle<float>(c.x - 70, c.y - R - 44, 140, 22);
    lr = lr.translated(0.0f, -Hk * 0.5f - (positions.size() % 2 == 1 ? 20.0f : 0.0f));
    if (label.isNotEmpty()) { print(label, lr, k == Knob::SMALL ? 16.0f : 17.5f, 1, TEXT, juce::Justification::centredBottom); labels[kn] = label; }
    placed.push_back({ "knob " + pkParamName(pr), juce::Rectangle<float>(c.x - R - 4, c.y - R - 4 - Hk * 0.5f, d + 8, d + 8 + Hk * 0.5f) });
    /* the positions' names round it */
    auto &F = Fonts::get();
    for (int i = 0; i < positions.size(); i++) {
        float a = -0.75f * PI + 1.5f * PI * (float)i / (float)juce::jmax(1, positions.size() - 1);
        float rr = R + 24.0f;
        P2 pt(c.x + std::sin(a) * rr, c.y - std::cos(a) * rr - Hk * 0.25f);
        float tw = juce::GlyphArrangement::getStringWidth(F.code(14.0f), positions[i]) + 4.0f;
        juce::Rectangle<float> wr;
        juce::Justification j = juce::Justification::centred;
        if (std::sin(a) < -0.3f) { wr = { pt.x - tw, pt.y - 8, tw, 16 }; j = juce::Justification::centredRight; }
        else if (std::sin(a) > 0.3f) { wr = { pt.x, pt.y - 8, tw, 16 }; j = juce::Justification::centredLeft; }
        else wr = { pt.x - tw * 0.5f, pt.y - (std::cos(a) > 0 ? 14.0f : 2.0f), tw, 16 };
        words.push_back({ positions[i], wr, j });
        placed.push_back({ "word " + positions[i], wr });
    }
    return kn;
}

Toggle *Panel::toggle(int pr, P2 c, float k, const juce::String &label, const juce::String &up, const juce::String &down)
{
    auto *t = new Toggle(*this, pr, (int)(c.x + c.y) % 3, k);
    owned.emplace_back(t); controls.push_back(t); addAndMakeVisible(t);
    t->setBounds(juce::Rectangle<float>(c.x - 20.0f * k, c.y - 27.0f * k, 40.0f * k, 54.0f * k).toNearestInt());
    placed.push_back({ "toggle " + label, juce::Rectangle<float>(c.x - 13.0f * k, c.y - 22.0f * k, 26.0f * k, 44.0f * k) });
    print(label, { c.x - 44, c.y - 22.0f * k - 26, 88, 20 }, 16.5f, 1, TEXT);
    labels[t] = label;
    auto &F = Fonts::get();
    auto wd = [&](const juce::String &w) { return juce::GlyphArrangement::getStringWidth(F.code(14.0f), w) + 6.0f; };
    words.push_back({ up, { c.x + 14.0f * k, c.y - 14.0f * k - 8, wd(up), 16 }, juce::Justification::centredLeft });
    words.push_back({ down, { c.x + 14.0f * k, c.y + 14.0f * k - 8, wd(down), 16 }, juce::Justification::centredLeft });
    placed.push_back({ "word " + up, words[words.size() - 2].r });
    placed.push_back({ "word " + down, words.back().r });
    return t;
}

HwButton *Panel::button(P2 c, float d, const juce::String &label)
{
    auto *b = new HwButton(d, (juce::uint32)(c.x * 131.0f + c.y * 17.0f));
    owned.emplace_back(b); addAndMakeVisible(b);
    b->setBounds(juce::Rectangle<float>(c.x - d * 0.5f - 10.0f, c.y - d * 0.5f - 10.0f, d + 20.0f, d + 20.0f).toNearestInt());
    float lw = juce::GlyphArrangement::getStringWidth(Fonts::get().code(15.0f), label) + 6.0f;
    juce::Rectangle<float> lr(c.x - lw * 0.5f, c.y + d * 0.5f + 8, lw, 16);
    prints.push_back({ label, lr, 13.5f, 2, juce::Justification::centredTop, MUTED.brighter(0.4f) });
    placed.push_back({ "button " + label, juce::Rectangle<float>(c.x - d * 0.5f - 2, c.y - d * 0.5f - 2, d + 4, d + 4) });
    placed.push_back({ "label " + label, lr });
    labels[b] = label;
    return b;
}

Light *Panel::light(P2 c, float r, Colour col)
{
    auto *l = new Light(col, r);
    owned.emplace_back(l); lights.push_back(l); addAndMakeVisible(l);
    float s = r * 12.0f;
    l->setBounds(juce::Rectangle<float>(c.x - s * 0.5f, c.y - s * 0.5f, s, s).toNearestInt());
    placed.push_back({ "light", juce::Rectangle<float>(c.x - r * 1.7f, c.y - r * 1.7f, r * 3.4f, r * 3.4f) });
    return l;
}

void Panel::box(const juce::String &name, juce::Rectangle<float> a)
{
    auto f = Fonts::get().heavy(19.0f);
    float tw = juce::GlyphArrangement::getStringWidth(f, name) + 18.0f;
    boxes.push_back({ name, a, { a.getX() + 10.0f, a.getY() - 11.0f, tw, 22.0f } });
}

juce::String Panel::labelFor(juce::Component *c) const
{
    auto it = labels.find(c);
    return it == labels.end() ? juce::String() : it->second;
}

void Panel::build()
{
    using K = Knob::Kind;
    /* ------------------------------------------------------------------------------ the top --- */
    placed.push_back({ "logo", { 62, 46, 106, 106 } });
    placed.push_back({ "name", { 184, 50, 520, 82 } });
    placed.push_back({ "subtitle", { 188, 134, 760, 22 } });
    addAndMakeVisible(display);
    display.setBounds(DISP_R.toNearestInt());
    placed.push_back({ "display", DISP_R.expanded(9.0f) });

    /* ---------------------------------------------------------------------------- the phone --- */
    box("PHONE", { PH_X0, A_Y, PH_X1 - PH_X0, A_B - A_Y });
    addAndMakeVisible(qr);
    qr.setBounds(QR_R.toNearestInt());
    placed.push_back({ "qr", QR_R.expanded(10.0f) });
    labels[&qr] = "QR CODE";
    addAndMakeVisible(address);
    address.colour = CYAN;
    address.setBounds(juce::Rectangle<float>(PH_X0 + 14, 534, PH_X1 - PH_X0 - 28, 22).toNearestInt());
    placed.push_back({ "address", address.getBounds().toFloat() });
    light({ 118, 592 }, 6.0f, CYAN)->level = [this] { return proc.link.listeners() > 0 ? 1.0f : 0.0f; };
    print("LIVE", { 98, 608, 40, 16 }, 13.5f, 2, MUTED.brighter(0.4f));
    button({ 268, 592 }, 26.0f, "NET")->onPress = [this] {
        int n = proc.link.addresses().size();
        if (n > 1) { proc.addressIndex.store((proc.addressIndex.load() + 1) % n); message("ADDRESS " + juce::String(proc.addressIndex.load() + 1) + " OF " + juce::String(n)); }
        else message(n == 1 ? "ONE NETWORK ONLY" : "NO NETWORK");
    };
    button({ 350, 592 }, 26.0f, "COPY")->onPress = [this] {
        auto u = proc.linkUrl();
        if (u.isNotEmpty()) { juce::SystemClipboard::copyTextToClipboard(u); message("ADDRESS COPIED"); }
    };

    /* ------------------------------------------------------------------------- the loudness --- */
    box("LOUDNESS", { LO_X0, A_Y, LO_X1 - LO_X0, A_B - A_Y });
    addAndMakeVisible(meter);
    meter.setBounds(VU_R.toNearestInt());
    placed.push_back({ "meter", VU_R.expanded(10.0f) });
    addAndMakeVisible(readout);
    readout.setBounds(READ_R.toNearestInt());
    placed.push_back({ "readout", READ_R });
    labels[&readout] = "READOUT";
    button({ 512, 592 }, 26.0f, "RESET")->onPress = [this] { proc.resetIntegrated.store(true); message("INTEGRATED RESET"); };
    print("NEEDLE: SHORT-TERM\nAGAINST THE TARGET", { 560, 574, 250, 38 }, 13.0f, 2, MUTED, juce::Justification::centredLeft);

    /* ---------------------------------------------------------------------- the translation --- */
    box("TRANSLATION", { TR_X0, A_Y, TR_X1 - TR_X0, A_B - A_Y });
    const float tc = mid(TR_X0, TR_X1);
    print("BASS LOST", { tc - 100, 252, 200, 22 }, 18.0f, 1, TEXT);
    print("BELOW A PHONE SPEAKER", { tc - 104, 276, 208, 18 }, 13.0f, 2, MUTED);
    addAndMakeVisible(bass);
    bass.setBounds(juce::Rectangle<float>(tc - 93, 302, 186, 40).toNearestInt());
    placed.push_back({ "bass ladder", { tc - 88, 310, 176, 24 } });
    print("MONO LOSS", { tc - 100, 402, 200, 22 }, 18.0f, 1, TEXT);
    print("GONE WHEN SUMMED", { tc - 104, 426, 208, 18 }, 13.0f, 2, MUTED);
    addAndMakeVisible(mono);
    mono.setBounds(juce::Rectangle<float>(tc - 93, 452, 186, 40).toNearestInt());
    placed.push_back({ "mono ladder", { tc - 88, 460, 176, 24 } });
    bass.warn = 0.5f; mono.warn = 0.3f;
    labels[&bass] = "BASS LOST"; labels[&mono] = "MONO LOSS";
    print("RED: CHECK IT\nON THE PHONE", { tc - 100, 560, 200, 40 }, 13.0f, 2, MUTED);

    /* ---------------------------------------------------------------------------- listen --- */
    box("LISTEN", { LI_X0, A_Y, LI_X1 - LI_X0, A_B - A_Y });
    toggle(P_SOURCE, { 1132, 330 }, 2.0f, "SOURCE", "MIX", "REF");
    toggle(P_MONO, { 1132, 530 }, 2.0f, "SPEAKERS", "STEREO", "MONO");
    knob(P_PLATFORM, K::MAIN, { 1334, 330 }, "PLAYS ON", { "OFF", "SPOTIFY", "YOUTUBE", "APPLE", "TIKTOK", "INSTA" });
    knob(P_SIM, K::MAIN, { 1334, 548 }, "SPEAKER SIM", { "OFF", "PHONE", "LAPTOP", "BUDS", "CAR" });

    /* ------------------------------------------------------------------------- reference --- */
    box("REFERENCE", { RF_X0, B_Y, RF_X1 - RF_X0, B_B - B_Y });
    button({ 100, 762 }, 26.0f, "LOAD")->onPress = [this] { loadReference(); };
    button({ 178, 762 }, 26.0f, "FROM TOP")->onPress = [this] { proc.restartReference(); message("REFERENCE FROM THE TOP"); };
    button({ 256, 762 }, 26.0f, "CLEAR")->onPress = [this] { proc.clearReference(); message("REFERENCE CLEARED"); };
    addAndMakeVisible(refDisplay);
    refDisplay.setBounds(REFD_R.toNearestInt());
    placed.push_back({ "ref display", REFD_R });
    refDisplay.onClick = [this] { loadReference(); };
    labels[&refDisplay] = "REFERENCE";
    toggle(P_MATCH, { 586, 786 }, 1.6f, "MATCH", "OFF", "ON");
    knob(P_REF_TRIM, K::SMALL, { 690, 792 }, "TRIM");
    words.push_back({ "-12", { 654, 826, 30, 14 }, juce::Justification::centred });
    words.push_back({ "+12", { 696, 826, 30, 14 }, juce::Justification::centred });

    /* ----------------------------------------------------------------------------- notes --- */
    box("NOTES FROM THE PHONE", { NO_X0, B_Y, NO_X1 - NO_X0, B_B - B_Y });
    addAndMakeVisible(notesView);
    notesView.setBounds(NOTES_R.toNearestInt());
    placed.push_back({ "notes", NOTES_R });
    labels[&notesView] = "NOTES";
    button({ 1386, 738 }, 26.0f, "COPY")->onPress = [this] {
        juce::String t;
        for (auto &n : proc.notes) t << pkSongTime(n.seconds) << "  " << n.text << "\n";
        juce::SystemClipboard::copyTextToClipboard(t);
        message(proc.notes.empty() ? "NO NOTES" : "NOTES COPIED");
    };
    button({ 1386, 812 }, 26.0f, "CLEAR")->onPress = [this] { proc.clearNotes(); message("NOTES CLEARED"); };
}

void Panel::loadReference()
{
    chooser = std::make_unique<juce::FileChooser>("A reference track", juce::File::getSpecialLocation(juce::File::userMusicDirectory),
                                                  "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");
    juce::Component::SafePointer<Panel> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self](const juce::FileChooser &fc) {
        if (!self) return;
        auto f = fc.getResult();
        if (!f.existsAsFile()) return;
        self->message("LOADING ...");
        self->proc.loadReference(f, [self](bool ok) { if (self) self->message(ok ? "REFERENCE LOADED" : "CAN'T READ THAT FILE"); });
    });
}

/* ------------------------------------------------------------------------------- the displays --- */
static juce::String lufsText(float v) { return v <= -69.0f ? "--" : juce::String(v, 1); }
static juce::String two(const juce::String &a, const juce::String &b, int c) { return a.substring(0, c - b.length() - 1).paddedRight(' ', c - b.length()) + b; }

void Panel::updateDisplays()
{
    auto now = Panel::now();
    const int C = 22;
    /* the top display: the name and version, then what happens */
    juce::String l2;
    int ln = proc.link.listeners();
    if (msg.isNotEmpty() && now - messageAt < 1800) l2 = msg;
    else if (lastTouched >= 0 && now - touchedAt < 2200) l2 = two(pkParamName(lastTouched), pkValueText(lastTouched, proc.value(lastTouched)), C);
    else if (proc.value(P_BYPASS) > 0.5f) l2 = "BYPASSED";
    else if (!proc.link.running()) l2 = "LINK OFF";
    else if (proc.linkUrl().isEmpty()) l2 = "NO NETWORK";
    else if (ln == 0) l2 = "SCAN THE CODE";
    else l2 = "LIVE: " + juce::String(ln) + (ln == 1 ? " PHONE" : " PHONES");
    display.set({ two("STR34M1X", "V" + juce::String(JucePlugin_VersionString), C), l2 });

    /* the readings */
    int pl = (int)std::lround(proc.value(P_PLATFORM));
    juce::String pg = pl == PL_OFF ? juce::String("OFF") : juce::String(pk_platform_name(pl)).substring(0, 7) + " " + (proc.platformGain.load() >= 0 ? "+" : "") + juce::String(proc.platformGain.load(), 1);
    float pk = proc.peakDb.load();
    readout.set({ two("ST " + lufsText(proc.shortTerm.load()), "INT " + lufsText(proc.integrated.load()), C),
                  two("PK " + (pk < -69.0f ? juce::String("--") : juce::String(pk, 1)), pg, C) });

    /* the reference */
    if (proc.hasReference()) {
        juce::String g = (proc.refGainDb.load() >= 0 ? "+" : "") + juce::String(proc.refGainDb.load(), 1) + " DB";
        refDisplay.set({ proc.referenceName().toUpperCase().retainCharacters("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.&()'!#+"),
                         two(proc.value(P_SOURCE) > 0.5f ? "PLAYING" : "READY", g, 18) });
    } else refDisplay.set({ "NO REFERENCE", "LOAD A TRACK" });

    /* the address and its code */
    auto u = proc.linkUrl();
    qr.setUrl(u);
    juce::String shown = u.isEmpty() ? juce::String(proc.link.running() ? "NO NETWORK" : "STARTING ...") : u.fromFirstOccurrenceOf("http://", false, false).upToLastOccurrenceOf("/", false, false);
    if (shown != address.text) { address.text = shown; address.repaint(); }

    if (proc.notesChanged) {
        proc.notesChanged = false;
        notesView.lines.clear();
        for (auto &n : proc.notes) notesView.lines.push_back({ pkSongTime(n.seconds), n.text.toUpperCase() });
        notesView.repaint();
    }
}

void Panel::timerCallback()
{
    for (auto *c : controls) if (c->changed()) c->repaint();
    for (auto *l : lights) {
        float v = l->level ? l->level() : 0.0f;
        if (std::abs(v - l->shown) > 0.01f) { l->shown = v; l->repaint(); }
    }
    /* the needle: the short-term against the platform's target (-14 with none), with a VU's ballistics */
    int pl = (int)std::lround(proc.value(P_PLATFORM));
    float target = pl == PL_OFF ? -14.0f : pk_platform_target(pl);
    float st = proc.shortTerm.load(), want = st <= -69.0f ? -40.0f : st - target;
    needle += (want - needle) * 0.25f;
    if (std::abs(needle - meter.lu) > 0.02f) { meter.lu = needle; meter.repaint(); }
    float b = proc.bassLost.load(), m = proc.monoLoss.load();
    if (std::abs(b - bass.v) > 0.004f) { bass.v = b; bass.repaint(); }
    if (std::abs(m - mono.v) > 0.004f) { mono.v = m; mono.repaint(); }
    updateDisplays();
}

/* ------------------------------------------------------------------------ the static picture --- */
void Panel::paintBackground(juce::Graphics &g)
{
    using namespace sr_art;
    auto &F = Fonts::get();
    /* the desk under it: dark, a little texture */
    g.fillAll(Colour(0xff0a0b0b));
    {
        juce::Random r(0xDE5Cu);
        for (int i = 0; i < 2600; i++) {
            g.setColour(Colour(0xff1b1d1e).withAlpha(0.25f + 0.4f * r.nextFloat()));
            g.fillEllipse(r.nextFloat() * W, r.nextFloat() * H, 0.6f + r.nextFloat() * 1.4f, 0.6f + r.nextFloat());
        }
    }
    for (int i = 0; i < 16; i++) {
        float t = (float)i / 15.0f;
        g.setColour(Colour::fromFloatRGBA(0, 0, 0, 0.09f * (1.0f - t)));
        g.fillRoundedRectangle(ENC.translated(4.0f + 10.0f * t, 8.0f + 14.0f * t).expanded(2.0f + 14.0f * t), ENC_R + 14.0f * t);
    }
    /* the face: matte black powder coat; fingerprints where hands go (round the buttons, the knobs) */
    {
        std::vector<sr_art::Print> pr = { { { 268 - ENC.getX(), 640 - ENC.getY() }, 10.0f, 0.4f, 31 }, { { 1300 - ENC.getX(), 412 - ENC.getY() }, 10.0f, -0.7f, 32 },
                                          { { 150 - ENC.getX(), 820 - ENC.getY() }, 9.0f, 0.9f, 33 }, { { 1410 - ENC.getX(), 860 - ENC.getY() }, 9.5f, -0.3f, 34 },
                                          { { 960 - ENC.getX(), 200 - ENC.getY() }, 8.5f, 1.2f, 35 }, { { 620 - ENC.getX(), 650 - ENC.getY() }, 8.0f, 0.2f, 36 } };
        auto face = powderCoat((int)ENC.getWidth(), (int)ENC.getHeight(), ART, FACE, 0xB1ADu, ENC.getX(), ENC.getY(), pr, 0.45f);
        juce::Graphics::ScopedSaveState ss(g);
        juce::Path clip; clip.addRoundedRectangle(ENC, ENC_R);
        g.reduceClipRegion(clip);
        g.setOpacity(1.0f); g.drawImage(face, ENC, juce::RectanglePlacement::stretchToFit);
        for (int i = 0; i < (int)BEVEL; i++) {
            float t = (float)i / BEVEL, k = 1.0f - t;
            auto r = ENC.reduced((float)i + 0.5f);
            juce::ColourGradient eg(Colour::fromFloatRGBA(1, 1, 1, 0.10f * k * k), r.getX(), r.getY(), Colour::fromFloatRGBA(0, 0, 0, 0.34f * k), r.getRight(), r.getBottom(), false);
            eg.addColour(0.45, Colour::fromFloatRGBA(1, 1, 1, 0.015f * k));
            eg.addColour(0.55, Colour::fromFloatRGBA(0, 0, 0, 0.06f * k));
            g.setGradientFill(eg);
            g.drawRoundedRectangle(r, juce::jmax(4.0f, ENC_R - (float)i), 1.1f);
        }
        juce::ColourGradient spot(Colour(0x38ffffff), 220, 34, Colour(0x00ffffff), 460, 34, true);
        g.setGradientFill(spot);
        g.drawRoundedRectangle(ENC.reduced(3.0f), ENC_R - 3.0f, 2.2f);
        g.setColour(Colour(0x22ffffff)); g.drawRoundedRectangle(ENC.reduced(BEVEL + 0.5f), ENC_R - BEVEL, 0.8f);
        scratches(g, ENC.reduced(BEVEL), 0x5C7Eu, Colour(0x26ffffff), Colour(0x30000000));
        /* a few chips on the front edge where it was carried around: bare metal */
        juce::Random r(0xC41Cu);
        for (int i = 0; i < 7; i++) {
            float x = ENC.getX() + 80.0f + r.nextFloat() * (ENC.getWidth() - 160.0f), y = ENC.getBottom() - 2.0f - r.nextFloat() * 8.0f;
            float w = 1.5f + 5.0f * r.nextFloat(), h = 1.0f + 2.5f * r.nextFloat();
            g.setColour(Colour(0xffa9adb0).withAlpha(0.55f + 0.35f * r.nextFloat())); g.fillEllipse(x, y, w, h);
            g.setColour(Colour(0x90000000)); g.fillEllipse(x + 0.6f, y + h * 0.5f, w, h * 0.6f);
        }
    }
    g.setColour(Colour(0xff000000)); g.drawRoundedRectangle(ENC.expanded(0.5f), ENC_R, 1.2f);
    /* the print: the logo's cloud, the name (its 3 in cyan), what it is */
    {
        auto logo = logoPrint();
        if (logo.isValid()) { g.setOpacity(0.95f); g.drawImage(logo, { 62, 46, 106, 106 }, juce::RectanglePlacement::stretchToFit); g.setOpacity(1.0f); }
        auto big = F.heavy(84.0f);
        float x = 184;
        for (auto part : { std::pair<const char *, Colour>{ "STR", TEXT }, { "34", CYAN }, { "M1X", TEXT } }) {
            g.setFont(big); g.setColour(part.second);
            float w = juce::GlyphArrangement::getStringWidth(big, part.first);
            g.drawText(part.first, juce::Rectangle<float>(x, 50, w + 10, 86), juce::Justification::centredLeft);
            x += w + 2;
        }
        g.setFont(F.code(16.0f)); g.setColour(CYAN.withAlpha(0.85f));
        g.drawText("MIX TO PHONE // CAR CHECK // PLATFORM PREVIEW // V" + juce::String(JucePlugin_VersionString),
                   juce::Rectangle<float>(188, 134, 760, 22), juce::Justification::centredLeft);
    }
    /* the windows: black bezels set into the face (the display, the meter, the readout, the code, the notes) */
    auto bezel = [&](juce::Rectangle<float> r, float e) {
        r = r.expanded(e);
        g.setColour(Colour(0x90000000)); g.fillRoundedRectangle(r.translated(1.5f, 2.5f), 6.0f);
        juce::ColourGradient bz(Colour(0xff2c2f31), r.getX(), r.getY(), Colour(0xff060707), r.getRight(), r.getBottom(), false);
        g.setGradientFill(bz); g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Colour(0x40ffffff)); g.drawRoundedRectangle(r.reduced(0.6f), 6.0f, 0.8f);
    };
    bezel(DISP_R, 9.0f); bezel(VU_R, 10.0f); bezel(READ_R, 6.0f); bezel(QR_R, 10.0f); bezel(NOTES_R, 6.0f); bezel(REFD_R, 6.0f);
    for (auto &lr : { juce::Rectangle<float>(mid(TR_X0, TR_X1) - 90, 309, 180, 26), juce::Rectangle<float>(mid(TR_X0, TR_X1) - 90, 459, 180, 26) }) {
        g.setColour(Colour(0xff050606)); g.fillRoundedRectangle(lr, 4.0f);
        g.setColour(Colour(0x30ffffff)); g.drawRoundedRectangle(lr.translated(0, 0.8f), 4.0f, 0.7f);
    }
    /* the ladders' numbers */
    g.setFont(F.code(12.5f)); g.setColour(MUTED.brighter(0.25f));
    for (float y : { 344.0f, 494.0f }) {
        float x0 = mid(TR_X0, TR_X1) - 17.0f * 4.5f;
        for (int i = 0; i < Ladder::N; i += 3)
            g.drawText(juce::String((i + 1) * 10), juce::Rectangle<float>(x0 + 17.0f * (float)i - 12, y, 24, 13), juce::Justification::centred);
        g.drawText("%", juce::Rectangle<float>(x0 + 17.0f * 9.0f + 6, y, 16, 13), juce::Justification::centred);
    }
    /* the boxes */
    for (auto &b : boxes) {
        auto a = b.area;
        g.setColour(CYAN.withAlpha(0.42f));
        float tx0 = b.tab.getX() - 3, tx1 = b.tab.getRight() + 3, rr = 8.0f;
        juce::Path p;
        p.startNewSubPath(tx1, a.getY());
        p.lineTo(a.getRight() - rr, a.getY()); p.quadraticTo(a.getRight(), a.getY(), a.getRight(), a.getY() + rr);
        p.lineTo(a.getRight(), a.getBottom() - rr); p.quadraticTo(a.getRight(), a.getBottom(), a.getRight() - rr, a.getBottom());
        p.lineTo(a.getX() + rr, a.getBottom()); p.quadraticTo(a.getX(), a.getBottom(), a.getX(), a.getBottom() - rr);
        p.lineTo(a.getX(), a.getY() + rr); p.quadraticTo(a.getX(), a.getY(), a.getX() + rr, a.getY());
        p.lineTo(tx0, a.getY());
        g.strokePath(p, juce::PathStrokeType(1.4f));
        g.setFont(F.heavy(19.0f)); g.setColour(CYAN);
        g.drawText(b.name, b.tab, juce::Justification::centred);
        szoom::record(b.area.expanded(6.0f), b.tab);
    }
    /* the scales round the knobs */
    for (auto &s : scales) {
        int n = s.count;
        for (int i = 0; i < n; i++) {
            float a = -0.75f * PI + 1.5f * PI * (float)i / (float)(n - 1);
            bool major = i == 0 || i == n - 1 || i == (n - 1) / 2 || n <= 6;
            float r0 = s.r - (major ? 5.0f : 3.0f), r1 = s.r;
            g.setColour(TEXT.withAlpha(major ? 0.85f : 0.45f));
            g.drawLine(s.c.x + std::sin(a) * r0, s.c.y - std::cos(a) * r0, s.c.x + std::sin(a) * r1, s.c.y - std::cos(a) * r1, major ? 1.5f : 1.0f);
        }
    }
    for (auto &w : words) {
        g.setFont(F.code(14.0f)); g.setColour(MUTED.brighter(0.35f));
        g.drawText(w.text, w.r, w.j);
    }
    for (auto &p : prints) {
        const float h = p.h < 14.0f ? p.h * 1.12f : p.h;
        auto r = p.r.withSizeKeepingCentre(p.r.getWidth(), p.r.getHeight() + (h - p.h) * 2.0f);
        g.setFont(p.font == 2 ? F.code(h) : p.font == 1 ? F.heavy(h) : F.label(h));
        g.setColour(p.c);
        g.drawFittedText(p.text, r.toNearestInt(), p.j, 3, 0.8f);
    }
    /* the foot of the face */
    g.setFont(F.code(12.5f)); g.setColour(MUTED);
    g.drawText("MIX BUS > YOUR WIFI > PHONE. NOTHING LEAVES YOUR NETWORK.", juce::Rectangle<float>(ENC.getX() + 40, 892, 620, 16), juce::Justification::centredLeft);
    g.drawText("RIGHT CLICK ANY KNOB: MIDI LEARN", juce::Rectangle<float>(1040, 892, 260, 16), juce::Justification::centredRight);
    g.setFont(F.heavy(15.0f)); g.setColour(CYAN.withAlpha(0.8f));
    g.drawText("swtdr34mz", juce::Rectangle<float>(1310, 890, 120, 20), juce::Justification::centredRight);
}

static juce::Image *backgroundCache = nullptr;
void Panel::paint(juce::Graphics &g)
{
    if (backgroundCache == nullptr) {
        backgroundCache = new juce::Image(juce::Image::RGB, (int)(W * ART), (int)(H * ART), true);
        juce::Graphics bg(*backgroundCache);
        bg.addTransform(juce::AffineTransform::scale(ART));
        paintBackground(bg);
    }
    g.setOpacity(1.0f); g.drawImage(*backgroundCache, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
}
void releaseBackground() { delete backgroundCache; backgroundCache = nullptr; }

std::vector<szoom::Section> Panel::zoomSections() const
{
    std::vector<szoom::Section> v;
    for (auto &b : boxes) v.push_back({ b.area.expanded(6.0f), b.tab });
    return v;
}

/* ----------------------------------------------------------------------------------- editor --- */
PkEditor::PkEditor(PkProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    proc.startLink();                     /* (the panel shows the code: the server runs from now on) */
    float s = proc.uiScale.load();
    if (s <= 0.0f) {
        auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
        if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            area = d->userArea;
        s = juce::jmin((float)area.getWidth() * 0.9f / (float)pk_ui::Panel::W, (float)area.getHeight() * 0.85f / (float)pk_ui::Panel::H, 1.2f);
    }
    s = juce::jlimit(0.35f, 1.5f, s);
    addAndMakeVisible(panel);
    zoom.setSections(panel.zoomSections());
    setResizable(true, true);
    getConstrainer()->setFixedAspectRatio((double)pk_ui::Panel::W / pk_ui::Panel::H);
    setResizeLimits(pk_ui::Panel::W * 7 / 20, pk_ui::Panel::H * 7 / 20, pk_ui::Panel::W * 3 / 2, pk_ui::Panel::H * 3 / 2);
    ready = true;
    setSize((int)std::lround(pk_ui::Panel::W * s), (int)std::lround(pk_ui::Panel::H * s));
    addAndMakeVisible(help);
    help.place(0.64f, 0.096f, 0.018f);
    swtd::fitToScreen(*this);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<pk_ui::Control *>(&c)) { int i = k->param; if (i >= 0 && i < (int)proc.getParameters().size()) f.param = proc.param(i); }
        f.label = panel.labelFor(&c);
        return f;
    });
}

PkEditor::~PkEditor() { PkProcessor::rememberScale(proc.uiScale.load()); }

void PkEditor::resized()
{
    help.place(0.64f, 0.096f, 0.018f);
    float s = (float)getWidth() / (float)pk_ui::Panel::W;
    zoom.resized();
    if (ready) proc.uiScale.store(s);
}
