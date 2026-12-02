/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (STR34M1X) */
/* The panel as a picture (for the README, the website and checking the look without a DAW), as it looks in use:
 * two phones listening, the meters moving, a reference loaded, a few notes.
 *   pk_render out.png [scale]                                                                                   */
#include "../../src/PluginEditor.h"
#include <iostream>

int main(int argc, char **argv)
{
    setenv("STR34M1X_ADDRESS", "192.168.178.42", 1);
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "panel.png";
    float scale = argc > 2 ? juce::String(argv[2]).getFloatValue() : 1.0f;
    {
        PkProcessor proc;
        proc.setValue(P_PLATFORM, (float)PL_SPOTIFY);
        proc.shortTerm.store(-11.6f); proc.integrated.store(-12.3f); proc.momentary.store(-11.0f); proc.peakDb.store(-0.4f);
        proc.bassLost.store(0.46f); proc.monoLoss.store(0.17f); proc.platformGain.store(-1.7f);
        proc.notes = { { 42.5, "BASS" }, { 67.1, "VOCAL TOO QUIET IN THE CAR" }, { 95.8, "HARSH" } };
        proc.notesChanged = true;
        pk_ui::Panel::clock = [] { return (juce::uint32)100000; };
        PkEditor ed(proc);
        auto &panel = ed.getPanel();
        panel.setTransform({});
        for (int i = 0; i < 60; i++) panel.refresh();
        auto img = panel.createComponentSnapshot(panel.getLocalBounds(), true, scale);
        juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
        f.deleteFile();
        juce::FileOutputStream os(f);
        juce::PNGImageFormat png;
        if (!png.writeImageToStream(img, os)) { std::cerr << "could not write " << out << "\n"; return 1; }
        std::cout << "wrote " << out << " (" << img.getWidth() << " x " << img.getHeight() << ")\n";
    }
    return 0;
}
