#pragma once
#include "Skin.h"
#include "../PluginProcessor.h"

namespace rich
{
struct Shared
{
    RichClipperProcessor& proc;
    Skin& skin;
    int mode() const              { return proc.value (id::mode) > 0.5f ? 1 : 0; }
    const Theme& th() const       { return theme (mode()); }
    bool on (const char* p) const { return proc.value (p) > 0.5f; }
    int  index (const char* p) const { return juce::roundToInt (proc.value (p)); }
    void set (const char* p, float v) { proc.rememberForUndo(); proc.setFromGui (p, v); }
};

/** Pieza del panel. Trabaja en coordenadas de la imagen de diseño y se redibuja solo si algo cambió. */
class RackItem : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit RackItem (Shared& s) : ui (s) {}
    virtual void tick (float dt) = 0;
    void place (juce::Rectangle<float> r) { setBounds (r.translated ((float) -Skin::OX, (float) -Skin::OY).getSmallestIntegerContainer()); }
protected:
    void toCanvas (juce::Graphics& g) const { g.setOrigin (-getX() - Skin::OX, -getY() - Skin::OY); }
    juce::Point<float> canvas (juce::Point<float> local) const { return local + getPosition().toFloat() + juce::Point<float> ((float) Skin::OX, (float) Skin::OY); }
    Shared& ui;
};

/** Perilla: arrastre, rueda, doble clic, escribir el valor, menú del host y accesibilidad. */
class Knob final : public RackItem
{
public:
    enum Ticks { none, fine, coarse };
    struct Spec
    {
        const char *id, *title, *sub, *lo, *hi;
        float x, y, r, arcR, arcW;  Ticks ticks;
        float titleY, titlePx, valueY, valuePx, loHiDx, loHiY;
        bool secondHue, bipolar;
    };
    Knob (Shared&, const Spec&);
    ~Knob() override;
    void paint (juce::Graphics&) override;
    void tick (float) override;
    bool hitTest (int, int) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
private:
    bool onValue (juce::Point<float> p) const { return std::abs (p.y - spec.valueY) < 11.0f; }
    juce::String valueText() const;
    void setNorm (float, bool gesture);
    void showEditor();
    const Spec spec;
    juce::RangedAudioParameter& param;
    bool hover = false, dragging = false;
    float dragNorm = 0, lastNorm = -1;  int lastMode = -1;
    juce::uint32 wheelTime = 0;
    juce::Point<float> from;
    std::unique_ptr<juce::TextEditor> editor;
};

/** Botón de panel. Todo su estado llega por funciones: no guarda copia de ningún parámetro. */
class Button final : public RackItem
{
public:
    enum Icon { noIcon, save, open, menu, gear, prev, next };
    Button (Shared&, juce::Rectangle<float> area, std::function<juce::String()> label, std::function<bool()> lit,
            std::function<void()> click, float px = 13.0f, Icon = noIcon);
    void paint (juce::Graphics&) override;
    void tick (float) override;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true;  repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hover = false; repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    std::function<bool()> shown;          // vacío = siempre visible
private:
    juce::Rectangle<float> area;
    std::function<juce::String()> label;  std::function<bool()> lit;  std::function<void()> click;
    float px;  Icon icon;
    bool hover = false, down = false;  juce::String lastKey;
};

/** Interruptor deslizante CEILING LINK. */
class Slide final : public RackItem
{
public:
    Slide (Shared&, const char* paramId, juce::Rectangle<float>);
    void paint (juce::Graphics&) override;
    void tick (float) override;
    void mouseDown (const juce::MouseEvent&) override { ui.set (pid, ui.on (pid) ? 0.0f : 1.0f); }
private:
    const char* pid;  juce::Rectangle<float> area;  float pos = 0;  int lastMode = -1;
};

/** Selector de presets con flechas. */
class PresetBox final : public RackItem
{
public:
    explicit PresetBox (Shared&);
    void paint (juce::Graphics&) override;
    void tick (float) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::String lastKey;
};

/** Reducción del Glue: 5 LED de 0 a 1 dB. Solo existe en el modo B. */
class GlueMeter final : public RackItem
{
public:
    explicit GlueMeter (Shared&);
    void paint (juce::Graphics&) override;
    void tick (float) override;
private:
    float db = 0;  int lastKey = -1;
};

/** Barra inferior: modo estéreo (clic para cambiarlo), filtro, latencia, CPU y créditos. */
class StatusBar final : public RackItem
{
public:
    explicit StatusBar (Shared&);
    void paint (juce::Graphics&) override;
    void tick (float) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::String modeText() const;
    juce::String lastKey;  float cpu = 0, wait = 0;
};
} // namespace rich
