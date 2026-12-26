#include "ScreenView.h"

namespace rich
{
using namespace juce;
namespace
{
constexpr float X0 = 526, X1 = 1063, gridTop = 187, gridBottom = 525, base = 549;      // zona de la gráfica
constexpr float perAmpX = 299, perAmpY = 266.5f;                                        // 0 dBFS -> (825, 282.5)
constexpr float waveMid = 375.5f, waveAmp = 93;
constexpr float meterTop = 211, perDb = 33;
constexpr float clipDb = 0.1f;                                                          // desde aquí se pinta como recorte
}

ScreenView::ScreenView (Shared& s) : RackItem (s), wave ((size_t) columns, WaveColumn { 0, 0, 0, 0, 0 })
{
    place ({ 418, 170, 646, 457 });
    setTitle ("Clipper display");
    setTooltip ("Click to reset held peak, RMS and max GR");
}

void ScreenView::tick (float dt)
{
    auto& t = ui.proc.engine.telemetry;
    bool dirty = false;

    WaveColumn c;
    while (t.popColumn (c)) { wave[(size_t) head] = c; head = (head + 1) % columns; dirty = true; }

    float pk = -100, gr = 0;
    for (int i = 0; i < 2; ++i)
    {
        const float l = Decibels::gainToDecibels (t.level[i].exchange (0.0f), -100.0f), r = t.reduction[i].exchange (0.0f);
        level[i] = jmax (l, level[i] - 24.0f * dt, -100.0f);
        red[i]   = jmax (r, red[i] - 14.0f * dt, 0.0f);
        pk = jmax (pk, l);  gr = jmax (gr, r);
    }
    const float d = jmin (t.drive.exchange (0.0f), 2.0f);
    dot = d > dot ? d : dot * std::exp (-dt * 6.0f);
    if (dot < 0.002f) dot = 0;

    if (pk >= peak) { peak = pk; peakHold = 1.5f; } else if ((peakHold -= dt) <= 0) peak = jmax (-100.0f, peak - 30.0f * dt);
    if (gr >= grMax) { grMax = gr; grHold = 3.0f; } else if ((grHold -= dt) <= 0) grMax = jmax (0.0f, grMax - 10.0f * dt);
    rms = Decibels::gainToDecibels (t.rms.load(), -100.0f);
    heldPeak = jmax (heldPeak, pk);  heldRms = jmax (heldRms, rms);  heldGr = jmax (heldGr, gr);

    String key;
    for (auto* p : { id::mode, id::ceiling, id::knee, id::curve, id::sat, id::wet, id::bypass }) key << ui.proc.value (p) << ";";
    key << roundToInt (level[0] * 6) << ";" << roundToInt (level[1] * 6) << ";" << roundToInt (red[0] * 6) << ";" << roundToInt (red[1] * 6) << ";"
        << roundToInt (dot * 200) << ";" << String (peak, 1) << String (rms, 1) << String (grMax, 1) << String (heldPeak, 1) << String (heldRms, 1) << String (heldGr, 1);
    if (dirty || key != lastKey) { lastKey = key; repaint(); }
}

void ScreenView::paint (Graphics& g)
{
    toCanvas (g);
    paintPlot (g);
    paintMeter (g);
    paintNumbers (g);
}

/*  Cada columna muestra el nivel de abajo hacia arriba. Lo que el clipper recorta aparece en rojo
    desde arriba: tantos dB en rojo como dB de reducción.                                         */
void ScreenView::paintMeter (Graphics& g) const
{
    const auto& t = ui.th();
    const auto& sk = ui.skin;
    sk.text (g, "GR dB", 470, 190, 13.0f, t.screenDim);
    for (int d = 0; d <= 12; ++d)
    {
        const float y = meterTop + perDb * (float) d;
        g.setColour (t.screenDim.withMultipliedAlpha (d % 2 ? 0.35f : 0.8f));
        g.fillRect (d % 2 ? 446.5f : 443.5f, y - 0.5f, d % 2 ? 3.0f : 5.0f, 1.0f);
        g.fillRect (492.0f, y - 0.5f, d % 2 ? 3.0f : 5.0f, 1.0f);
        if (d % 2) continue;
        const auto s = d == 0 ? String ("0") : "-" + String (d);
        sk.text (g, s, 440, y, 12.0f, t.screenText, Justification::right);
        sk.text (g, s, 500, y, 12.0f, t.screenText, Justification::left);
    }
    constexpr int n = 52;
    const float pitch = 12.0f * perDb / (float) n;
    for (int c = 0; c < 2; ++c)
    {
        const float x = c == 0 ? 452.0f : 473.0f;
        for (int i = 0; i < n; ++i)
        {
            const float db = ((float) i + 0.5f) * 12.0f / (float) n, y = meterTop + pitch * (float) i;
            const Rectangle<float> r (x, y + 1.2f, 15.5f, pitch - 2.6f);
            const bool cut = red[c] > clipDb && (db <= red[c] || i == 0), on = -db <= level[c];
            if (cut || on)
            {
                const auto col = cut ? t.segClip : t.seg;
                g.setColour (col.withMultipliedAlpha (0.20f));  g.fillRect (r.expanded (2.0f, 1.4f));
                g.setColour (col);                              g.fillRect (r);
                g.setColour (Colours::white.withAlpha (0.22f)); g.fillRect (r.withHeight (1.4f));
            }
            else { g.setColour (t.segOff); g.fillRect (r); }
        }
    }
}

void ScreenView::paintPlot (Graphics& g) const
{
    const auto& t = ui.th();
    g.setColour (t.grid);
    for (int i = 1; i <= 10; ++i) g.fillRect (X0 + 48.9f * (float) i - 0.5f, gridTop, 1.0f, gridBottom - gridTop);
    for (int i = 0; i <= 7; ++i)  g.fillRect (X0, gridTop + (gridBottom - gridTop) / 7.0f * (float) i - 0.5f, X1 - X0, 1.0f);
    g.fillRect (X0 - 0.5f, 170.0f, 1.0f, 457.0f);
    g.fillRect (X0, 550.5f, 914.0f - X0, 1.0f);

    // ---- forma de onda: verde solo donde el clipper está recortando
    const float C = Decibels::decibelsToGain (ui.proc.value (id::ceiling));
    RectangleList<float> body, core, cutBody, cutCore, removed;
    auto add = [] (RectangleList<float>& l, float x, float lo, float hi, float k)
    {
        const float y0 = waveMid - hi * waveAmp * k, y1 = waveMid - lo * waveAmp * k;
        l.addWithoutMerging ({ x, y0, 1.0f, jmax (0.8f, y1 - y0) });
    };
    for (int i = 0; i < columns; ++i)
    {
        const auto& w = wave[(size_t) ((head + i) % columns)];
        const float x = X0 + (float) i;
        const bool cut = w.reductionDb > clipDb;
        add (cut ? cutBody : body, x, w.outMin, w.outMax, 1.0f);
        add (cut ? cutCore : core, x, w.outMin, w.outMax, 0.62f);
        if (cut)
        {
            const float top = jmin (w.inMax, 1.95f), low = jmax (w.inMin, -1.55f);
            if (top > w.outMax) removed.addWithoutMerging ({ x, waveMid - top * waveAmp, 1.0f, (top - w.outMax) * waveAmp });
            if (low < w.outMin) removed.addWithoutMerging ({ x, waveMid - w.outMin * waveAmp, 1.0f, (w.outMin - low) * waveAmp });
        }
    }
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (Rectangle<int> ((int) X0, 172, (int) (X1 - X0), 352));
        g.setColour (t.waveClipCore.withAlpha (0.20f));  g.fillRectList (removed);       // lo que se quitó
        g.setColour (t.wave.withAlpha (0.88f));          g.fillRectList (body);
        g.setColour (t.waveClip.withAlpha (0.92f));      g.fillRectList (cutBody);
        g.setColour (t.waveCore.withAlpha (0.78f));      g.fillRectList (core);
        g.setColour (t.waveClipCore.withAlpha (0.85f));  g.fillRectList (cutCore);
        const float dash[] { 2.0f, 2.5f };
        g.setColour (t.curve.withAlpha (0.55f));
        for (float s : { 1.0f, -1.0f }) g.drawDashedLine ({ X0, waveMid - s * C * waveAmp, X1, waveMid - s * C * waveAmp }, dash, 2, 1.0f);
    }

    // ---- curva de transferencia: la misma función que procesa el audio
    ClipShape shape;  shape.set (C, ui.proc.value (id::knee) * 0.01f);
    Saturator sat;    sat.set (C, ui.proc.value (id::sat) * 0.01f);
    const int kind = ui.index (id::curve);
    const float wet = ui.on (id::bypass) ? 0.0f : ui.proc.value (id::wet) * 0.01f;
    auto f = [&] (float x) { return base - perAmpY * displayTransfer (x, shape, sat, kind, wet); };

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (Rectangle<int> ((int) X0, 172, (int) (X1 - X0), 378));
    g.setColour (t.curve.withAlpha (0.5f));
    g.drawLine (X0, base, X0 + 1.355f * perAmpX, base - 1.355f * perAmpY, 1.1f);

    Path p;  p.startNewSubPath (X0, base);
    const float xMax = (X1 - X0) / perAmpX;
    for (int i = 1; i <= 260; ++i) { const float x = xMax * (float) i / 260.0f; p.lineTo (X0 + x * perAmpX, f (x)); }
    auto pen = [] (float w) { return PathStrokeType (w, PathStrokeType::curved, PathStrokeType::butt); };
    g.setColour (t.curveGlow.withAlpha (0.12f));  g.strokePath (p, pen (13.0f));
    g.setColour (t.curveGlow.withAlpha (0.26f));  g.strokePath (p, pen (7.0f));
    g.setColour (t.curve);                        g.strokePath (p, pen (3.2f));
    g.setColour (Colours::white.withAlpha (0.35f)); g.strokePath (p, pen (1.0f));

    if (dot > 0.01f)
    {
        const float x = jmin (dot, xMax - 0.02f), px = X0 + x * perAmpX, py = f (x);
        const auto c = red[0] > clipDb || red[1] > clipDb ? t.waveClipCore : t.curve;
        auto disc = [&] (float r, Colour k) { g.setColour (k); g.fillEllipse (px - r, py - r, 2 * r, 2 * r); };
        disc (8.0f, c.withAlpha (0.3f));  disc (5.0f, c);  disc (2.4f, Colours::white);
    }
}

void ScreenView::paintNumbers (Graphics& g) const
{
    const auto& t = ui.th();
    const auto& sk = ui.skin;
    auto num = [] (float v) { return v < -90.0f ? String ("-inf") : String (std::abs (v) < 0.05f ? 0.0f : v, 1); };
    const float crest = peak > -90 && rms > -90 ? jmax (0.0f, peak - rms) : 0.0f;
    const std::tuple<const char*, String, bool> big[] { { "PEAK:", num (peak), false }, { "RMS:", num (rms), false }, { "CREST:", String (crest, 1), false }, { "MAX GR:", num (-grMax), true } };
    const float xs[] { 543, 640, 737, 826 };
    int i = 0;
    for (const auto& [name, v, isGr] : big)
    {
        const float x = xs[i++];
        sk.text (g, name, x, 575, 13.0f, t.screenDim, Justification::left);
        sk.text (g, v + " dB", x, 599, 19.5f, isGr ? t.gr : t.number, Justification::left, true);
    }
    const std::tuple<const char*, String, bool> held[] { { "PEAK:", num (heldPeak), false }, { "RMS:", num (heldRms), false }, { "MAX GR:", num (-heldGr), true } };
    float y = 572;
    for (const auto& [name, v, isGr] : held)
    {
        sk.text (g, name, 945, y, 12.5f, t.screenDim, Justification::left);
        sk.text (g, v + " dB", 1052, y, 12.5f, isGr ? t.gr : t.number, Justification::right, true);
        y += 18.8f;
    }
}
} // namespace rich
