#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

/*  Interfaz de RICH CLIPPER. Esta carpeta solo dibuja: lee parámetros y telemetría, nunca toca el audio.
    El diseño usa las coordenadas de las imágenes originales; la ventana es un recorte de W x H que
    empieza en (OX, OY). Las dos pieles comparten geometría, así que A/B cambia al instante.           */
namespace rich
{
struct Theme
{
    juce::Colour text, dim, value, arc, arc2, arcOff, tick, pointer, pointerEdge,
                 btn0, btn1, btnEdge, lit0, lit1, litEdge, litGlow, field, fieldText,
                 screenText, screenDim, grid, curve, curveGlow, wave, waveCore, waveClip, waveClipCore,
                 seg, segOff, segClip, gr, number;
    bool dark;
};
const Theme& theme (int mode);

class Skin
{
public:
    static constexpr int W = 1248, H = 628, OX = 48, OY = 64;
    Skin();
    void prepare (float physicalScale);
    const juce::Image& background (int mode) const noexcept { return fitted[(size_t) (mode == 1 ? 1 : 0)]; }

    juce::Font font (float px, bool medium = false) const;
    float width (const juce::String&, float px, bool medium = false) const;
    void text (juce::Graphics&, const juce::String&, float x, float y, float px, juce::Colour,
               juce::Justification = juce::Justification::centred, bool medium = false) const;
    static void button (juce::Graphics&, juce::Rectangle<float>, const Theme&, bool lit, bool hover, bool down);

private:
    std::array<juce::Image, 2> original, fitted;
    juce::Typeface::Ptr regular, medium;
    float scale = 0.0f;
};

inline float approach (float v, float to, float dt, float rate) noexcept
{
    return std::abs (to - v) < 0.002f ? to : v + (to - v) * juce::jmin (1.0f, dt * rate);
}
} // namespace rich
