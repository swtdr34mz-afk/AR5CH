/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (AR5CH) */
/* AR5CH's own parts, pixel by pixel under one lamp (up and to the left): the tall scalloped knob with its spun metal
 * cap (bright aluminium, or black for the endless ones), the keys whose rim glows from inside, the panel's fine black
 * coat with the lamp in it, the wells pressed into it. */
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace parts
{
const juce::Colour ICE(0xff7fdcff), ICE_DEEP(0xff1477b8), PRINT(0xffd4d8da);

/* a knob as an image, (d * 1.6) square, its middle in the middle; the scallops, the pointer and the wear turn with the
 * angle, the light on the metal stays where the lamp is */
juce::Image knob(float d, bool bright, bool pointer, float angle, juce::uint32 seed, float scale);

/* a key: black cap, its translucent rim lit by on (0..1); down: pressed; the glow stays inside area */
void key(juce::Graphics &g, juce::Rectangle<float> area, float margin, float on, bool down, juce::uint32 seed);

/* a small lit bar (the slider's segments, a step's light) */
void bar(juce::Graphics &g, juce::Rectangle<float> r, float on, float glow);

/* the panel's coat: near black, a fine grain that glints under the lamp; ox, oy: where the piece lies on the panel */
juce::Image coat(int w, int h, float scale, juce::Colour base, float lampX, float lampY, float lampR, juce::uint32 seed);

/* a well pressed into the panel: its four walls, each in its own light, and the floor */
void well(juce::Graphics &g, juce::Rectangle<float> r, float wall, juce::Colour floor);
} // namespace parts
