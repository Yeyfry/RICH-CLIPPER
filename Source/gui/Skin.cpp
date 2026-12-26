#include "Skin.h"
#include "BinaryData.h"

namespace rich
{
using juce::Colour;

const Theme& theme (int mode)
{
    static const Theme t[2] = { [] { Theme a;
        // MODO A - rosa metálico, contraste alto; onda y medidor en cian
        a.text = Colour (0xfffdeef4);  a.dim = Colour (0xffeab3c8);  a.value = Colour (0xffff9dbf);
        a.arc = Colour (0xffff7aa8);   a.arc2 = Colour (0xfff864c4);  a.arcOff = Colour (0x55ff86b0);
        a.tick = Colour (0xffe58fae);  a.pointer = Colour (0xffff8fb8); a.pointerEdge = Colour (0xffc4205f);
        a.btn0 = Colour (0xffb02456);  a.btn1 = Colour (0xff8e1742);  a.btnEdge = Colour (0xffd9628f);
        a.lit0 = Colour (0xffe23b7f);  a.lit1 = Colour (0xffc42464);  a.litEdge = Colour (0xffffa3c4);  a.litGlow = Colour (0x40ff6fa6);
        a.field = Colour (0xff3a0a20); a.fieldText = Colour (0xfff6dfe8);
        a.screenText = Colour (0xffe9e2e6); a.screenDim = Colour (0xffc0aab4); a.grid = Colour (0x66d14d86);
        a.curve = Colour (0xffff4f97); a.curveGlow = Colour (0xffff2f86);
        a.wave = Colour (0xff2fa9c1);  a.waveCore = Colour (0xff4fd6ee); a.waveClip = Colour (0xff1fae5e); a.waveClipCore = Colour (0xff3df08c);
        a.seg = Colour (0xff3fd0ea);   a.segOff = Colour (0xff35252f);  a.segClip = Colour (0xffff2f3a);
        a.gr = Colour (0xff45d3ea);    a.number = Colour (0xfff3eef1);  a.dark = false;  return a; }(),
      [] { Theme b;
        // MODO B - carbón mate; onda y medidor en gris azulado
        b.text = Colour (0xffece6e9);  b.dim = Colour (0xffa3969d);  b.value = Colour (0xffff7fa6);
        b.arc = Colour (0xffff6f9c);   b.arc2 = Colour (0xffff4fcb);  b.arcOff = Colour (0x55a58a99);
        b.tick = Colour (0xff8d7f87);  b.pointer = Colour (0xffff5fa0); b.pointerEdge = Colour (0x00000000);
        b.btn0 = Colour (0xff3a2a33);  b.btn1 = Colour (0xff2a1f26);  b.btnEdge = Colour (0xff5b4853);
        b.lit0 = Colour (0xffb42d66);  b.lit1 = Colour (0xff8f2350);  b.litEdge = Colour (0xffff6aa0);  b.litGlow = Colour (0x55ff3f86);
        b.field = Colour (0xff17100f); b.fieldText = Colour (0xffdcd5d8);
        b.screenText = Colour (0xffdedadc); b.screenDim = Colour (0xffa59ca1); b.grid = Colour (0x55a84470);
        b.curve = Colour (0xffff8fb4); b.curveGlow = Colour (0xffff3f7f);
        b.wave = Colour (0xff7f92a0);  b.waveCore = Colour (0xffbccad4); b.waveClip = Colour (0xff1c9a55); b.waveClipCore = Colour (0xff36e583);
        b.seg = Colour (0xffb4c4cf);   b.segOff = Colour (0xff2b2227);  b.segClip = Colour (0xffff343c);
        b.gr = Colour (0xffff6f94);    b.number = Colour (0xffe8eef4);  b.dark = true;  return b; }() };
    return t[mode == 1 ? 1 : 0];
}

Skin::Skin()
{
    original[0] = juce::ImageFileFormat::loadFrom (BinaryData::bg_a_jpg, (size_t) BinaryData::bg_a_jpgSize);
    original[1] = juce::ImageFileFormat::loadFrom (BinaryData::bg_b_jpg, (size_t) BinaryData::bg_b_jpgSize);
    regular = juce::Typeface::createSystemTypefaceFor (BinaryData::RichPanelRegular_ttf, BinaryData::RichPanelRegular_ttfSize);
    medium  = juce::Typeface::createSystemTypefaceFor (BinaryData::RichPanelMedium_ttf,  BinaryData::RichPanelMedium_ttfSize);
    prepare (1.0f);
}

void Skin::prepare (float physicalScale)
{
    physicalScale = juce::jlimit (0.25f, 4.0f, physicalScale);
    if (std::abs (physicalScale - scale) < 0.001f) return;
    scale = physicalScale;
    const int target = juce::roundToInt ((float) W * scale), height = juce::roundToInt ((float) H * scale);
    for (size_t i = 0; i < original.size(); ++i)
    {
        auto im = original[i];
        while (im.getWidth() >= target * 2) im = im.rescaled (im.getWidth() / 2, im.getHeight() / 2, juce::Graphics::mediumResamplingQuality);
        if (im.getWidth() > target)         im = im.rescaled (target, height, juce::Graphics::highResamplingQuality);
        fitted[i] = im;
    }
}

juce::Font Skin::font (float px, bool m) const { return juce::Font (juce::FontOptions (m ? medium : regular).withPointHeight (px)); }
float Skin::width (const juce::String& s, float px, bool m) const { return juce::GlyphArrangement::getStringWidth (font (px, m), s); }

void Skin::text (juce::Graphics& g, const juce::String& s, float x, float y, float px, Colour c, juce::Justification just, bool m) const
{
    const auto f = font (px, m);
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, s, 0.0f, 0.0f);
    const float w = juce::GlyphArrangement::getStringWidth (f, s);
    if (just.testFlags (juce::Justification::right))                    x -= w;
    else if (just.testFlags (juce::Justification::horizontallyCentred)) x -= w * 0.5f;
    g.setColour (c);
    ga.draw (g, juce::AffineTransform::translation (x, y + px * 0.355f));
}

void Skin::button (juce::Graphics& g, juce::Rectangle<float> r, const Theme& t, bool lit, bool hover, bool down)
{
    constexpr float rad = 4.0f;
    if (lit) for (float e : { 5.0f, 3.0f, 1.5f }) { g.setColour (t.litGlow.withMultipliedAlpha (0.45f)); g.fillRoundedRectangle (r.expanded (e), rad + e); }
    g.setColour (juce::Colours::black.withAlpha (t.dark ? 0.55f : 0.38f));
    g.fillRoundedRectangle (r.expanded (1.6f), rad + 1.6f);
    auto a = lit ? t.lit0 : t.btn0, b = lit ? t.lit1 : t.btn1;
    if (hover) { a = a.brighter (0.12f); b = b.brighter (0.12f); }
    if (down)  { a = a.darker (0.25f);   b = b.darker (0.25f); }
    g.setGradientFill (juce::ColourGradient (a, 0, r.getY(), b, 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, rad);
    g.setColour ((lit ? t.litEdge : t.btnEdge).withMultipliedAlpha (lit ? 0.85f : 0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
}
} // namespace rich
