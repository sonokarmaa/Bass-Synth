#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace greco::theme
{
using juce::Colour;
inline const Colour bg        { 0xff141517 };
inline const Colour bgLight   { 0xff1b1c1f };
inline const Colour panel     { 0xff222428 };
inline const Colour panelHi   { 0xff2d3036 };
inline const Colour border    { 0xff3a3d44 };
inline const Colour knobDark  { 0xff1a1b1e };
inline const Colour knobMid   { 0xff3b3e45 };
inline const Colour knobLight { 0xff5a5e68 };
inline const Colour text      { 0xffd3d6db };
inline const Colour textDim   { 0xff868b94 };
inline const Colour accent    { 0xffff9f1c };   // amber LED
inline const Colour accentDim { 0xff7a4d0d };
inline const Colour scope     { 0xff59e0a8 };

inline juce::Font font (float h, bool bold = false)
{
    auto o = juce::FontOptions (h);
    if (bold) o = o.withStyle ("Bold");
    return juce::Font (o);
}
}
