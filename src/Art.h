/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (SCHALL&RAUM) */
/* The panel's materials, each a surface lit pixel by pixel by one desk lamp (above the panel's top left, a little in
 * front of it) and seen from the player's eye: the face of ground aluminium (its grinding lines, the lamp's reflection
 * drawn out across them as ground metal does it, fingerprints in it, polished where hands go, dust), the EDIT strip's
 * charcoal powder coat, the oiled oak cheeks with their varnish catching the lamp only here and there, the knobs (black
 * plastic: a ribbed side, a fillet, a satin top - each one its own), the buttons' caps, the faders' caps. Drawn once,
 * kept as images at 2 or 3 pixels a unit. */
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace sr_art {

struct Light { float lx, ly, lz, vx, vy, vz; };    /* the lamp and the eye, in panel units (z: above the panel) */
extern const Light LAMP;
struct Print { juce::Point<float> at; float size, angle; juce::uint32 seed; };   /* a fingerprint */

/* ground aluminium (base: its colour), polished near the wear areas, fingerprints, dust; the panel's origin offset
   (ox, oy) places it under the lamp */
juce::Image groundMetal(int w, int h, float scale, juce::Colour base, juce::uint32 seed, float ox, float oy,
                        const std::vector<juce::Rectangle<float>> &wear, const std::vector<Print> &prints);
juce::Image powderCoat(int w, int h, float scale, juce::Colour base, juce::uint32 seed, float ox, float oy,
                       const std::vector<Print> &prints, float sheen = 1.0f);
juce::Image woodCheek(int w, int h, float scale, bool right, float ox);
void scratches(juce::Graphics &g, juce::Rectangle<float> a, juce::uint32 seed, juce::Colour light, juce::Colour dark);

/* a knob: its body (lit, without the pointer) and its gloss (the lamp's reflection, drawn over the pointer) */
struct KnobImages { juce::Image body, gloss; float size; };
KnobImages knob(float d, juce::Point<float> at, juce::uint32 variant, float scale);
juce::Image buttonCap(float d, juce::Point<float> at, juce::uint32 variant, float scale);   /* (d + 20) square */
juce::Image faderCap(juce::Point<float> at, juce::uint32 variant, float scale);             /* 44 x 34 */

void led(juce::Graphics &g, juce::Point<float> c, float r, float on, juce::Colour col);       /* with its bezel */
void jack(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 v);
void screw(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 seed, bool black);
void rearStrip(juce::Graphics &g, juce::Rectangle<float> r);
void rearJack(juce::Graphics &g, juce::Point<float> c, float r, juce::uint32 v);
void rearSwitch(juce::Graphics &g, juce::Point<float> c);
void rearMidi(juce::Graphics &g, juce::Point<float> c, float r);
/* SCHALL&RAUM's own */
/* hammertone enamel: the paint dried into little craters, each catching the lamp its own way */
juce::Image hammertone(int w, int h, float scale, juce::Colour base, juce::uint32 seed, float ox, float oy,
                       const std::vector<Print> &prints);
/* the VU meter's face (w x h, its scale in dB from -20 .. +3; gr: a gain-reduction meter, 0 at the right) */
juce::Image vuFace(float w, float h, float scale, juce::uint32 seed);
/* the meter's needle (v: 0 .. 1 of its swing), the glass over it with its dust and the lamp in it */
void vuNeedle(juce::Graphics &g, juce::Rectangle<float> r, float v);
void vuGlass(juce::Graphics &g, juce::Rectangle<float> r, juce::uint32 seed);
/* a jewel lamp: a faceted glass dome in a chrome bezel (on 0..1) */
void jewel(juce::Graphics &g, juce::Point<float> c, float r, float on, juce::Colour col, juce::uint32 seed);
/* a little neon bulb behind a window: two electrodes, the orange glow round the one that is lit (on 0..1) */
void neon(juce::Graphics &g, juce::Point<float> c, float r, float on, juce::uint32 seed);
/* an engraved plate's lettering: cut into the metal, its walls dark below, catching the lamp above */
void engraved(juce::Graphics &g, const juce::String &t, juce::Rectangle<float> r, const juce::Font &f, juce::Justification j, juce::Colour fill);
/* a guitar pedal's footswitch (3PDT): the chrome dome, its knurled skirt, the hex nut and the washer; 136 x 136 units,
   its shadow in it; down: the cap pressed */
juce::Image footswitch(float scale, juce::Point<float> at, bool down);
/* the pedalboard under the pedal: the dark loop side of the velcro */
juce::Image velcro(int w, int h, float scale, juce::uint32 seed);
/* STR34M1X: the loudness meter's card (0 LU = the target, -20 .. +3) and where a reading sits on it (for vuNeedle) */
juce::Image vuFaceLU(float w, float h, float scale, juce::uint32 seed);
float luPos(float lu);
void releaseCaches();

} // namespace sr_art
