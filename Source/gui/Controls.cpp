#include "Controls.h"

namespace rich
{
using namespace juce;
static Colour a (Colour c, float k) { return c.withMultipliedAlpha (k); }

//============================================================================== Knob
Knob::Knob (Shared& s, const Spec& sp) : RackItem (s), spec (sp), param (*s.proc.apvts.getParameter (sp.id))
{
    const float half = jmax (sp.loHiDx + 24.0f, sp.arcR + 24.0f), y0 = jmin (sp.titleY - 12.0f, sp.y - sp.arcR - 18.0f);
    place ({ sp.x - half, y0, half * 2.0f, jmax (sp.valueY, sp.loHiY) + 13.0f - y0 });
    setTitle (param.getName (64));
    setMouseCursor (MouseCursor::UpDownResizeCursor);
}
Knob::~Knob() = default;

bool Knob::hitTest (int lx, int ly)
{
    const auto p = canvas (Point<int> (lx, ly).toFloat());
    return p.getDistanceFrom ({ spec.x, spec.y }) < spec.arcR + 6.0f || (onValue (p) && std::abs (p.x - spec.x) < 40.0f);
}

String Knob::valueText() const
{
    const auto unit = param.getLabel();
    return param.getCurrentValueAsText() + (unit == "%" ? "%" : " " + unit);
}

void Knob::setNorm (float v, bool gesture)
{
    v = param.convertTo0to1 (param.convertFrom0to1 (jlimit (0.0f, 1.0f, v)));
    if (gesture) param.beginChangeGesture();
    param.setValueNotifyingHost (v);
    if (gesture) param.endChangeGesture();
}

void Knob::mouseDown (const MouseEvent& e)
{
    editor.reset();
    if (e.mods.isPopupMenu())
    {
        if (auto* ed = findParentComponentOfClass<AudioProcessorEditor>())
            if (auto* host = ed->getHostContext())
                if (auto m = host->getContextMenuForParameter (&param)) { m->showNativeMenu (ed->getLocalPoint (nullptr, e.getScreenPosition())); return; }
        showEditor();
        return;
    }
    ui.proc.rememberForUndo();
    param.beginChangeGesture();
    dragging = true;
    from = canvas (e.position);
    dragNorm = param.getValue();
}

void Knob::mouseDrag (const MouseEvent& e)
{
    if (! dragging) return;
    const auto p = canvas (e.position);
    dragNorm = jlimit (0.0f, 1.0f, dragNorm + ((from.y - p.y) + (p.x - from.x) * 0.5f) / 180.0f * (e.mods.isShiftDown() ? 0.2f : 1.0f));
    from = p;
    setNorm (dragNorm, false);
}

void Knob::mouseUp (const MouseEvent& e)
{
    if (! dragging) return;
    dragging = false;
    param.endChangeGesture();
    if (onValue (canvas (e.position)) && ! e.mouseWasDraggedSinceMouseDown()) showEditor();
}

void Knob::mouseDoubleClick (const MouseEvent& e)
{
    if (onValue (canvas (e.position))) return;
    setNorm (param.getDefaultValue(), ! dragging);
    dragNorm = param.getValue();
}

void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    if (dragging || approximatelyEqual (w.deltaY, 0.0f)) return;
    const auto now = Time::getMillisecondCounter();
    if (now - wheelTime > 900) ui.proc.rememberForUndo();
    wheelTime = now;
    const float d = (w.isReversed ? -w.deltaY : w.deltaY) * (e.mods.isShiftDown() ? 0.02f : 0.1f);
    setNorm (param.getValue() + (std::abs (d) < 0.002f ? (d > 0 ? 0.002f : -0.002f) : d), true);
}

void Knob::showEditor()
{
    editor = std::make_unique<TextEditor>();
    auto& t = *editor;
    t.setFont (ui.skin.font (15.0f, true));
    t.setJustification (Justification::centred);
    t.setColour (TextEditor::backgroundColourId, Colour (0xff15090f));
    t.setColour (TextEditor::textColourId, Colours::white);
    t.setColour (TextEditor::outlineColourId, ui.th().arc);
    t.setColour (TextEditor::focusedOutlineColourId, ui.th().arc);
    t.setBounds (Rectangle<float> (spec.x - 36.0f, spec.valueY - 11.0f, 72.0f, 22.0f).toNearestInt() - getPosition() - Point<int> (Skin::OX, Skin::OY));
    t.setText (param.getCurrentValueAsText(), false);
    addAndMakeVisible (t);
    t.selectAll();
    t.grabKeyboardFocus();
    auto close = [safe = SafePointer<Knob> (this)] { MessageManager::callAsync ([safe] { if (safe != nullptr) safe->editor.reset(); }); };
    t.onEscapeKey = close;
    t.onFocusLost = close;
    t.onReturnKey = [this, close]
    {
        if (editor->getText().containsAnyOf ("0123456789")) { ui.proc.rememberForUndo(); setNorm (param.getValueForText (editor->getText()), true); }
        close();
    };
}

std::unique_ptr<AccessibilityHandler> Knob::createAccessibilityHandler()
{
    struct Value final : AccessibilityValueInterface
    {
        explicit Value (Knob& o) : c (o) {}
        bool isReadOnly() const override                 { return false; }
        double getCurrentValue() const override          { return c.param.convertFrom0to1 (c.param.getValue()); }
        String getCurrentValueAsString() const override  { return c.valueText(); }
        void setValue (double v) override                { c.ui.proc.rememberForUndo(); c.setNorm (c.param.convertTo0to1 ((float) v), true); }
        void setValueAsString (const String& s) override { setValue (c.param.convertFrom0to1 (c.param.getValueForText (s))); }
        AccessibleValueRange getRange() const override
        {
            const auto& r = c.param.getNormalisableRange();
            return { { (double) r.start, (double) r.end }, (double) r.interval };
        }
        Knob& c;
    };
    return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::slider, AccessibilityActions{},
                                                   AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
}

void Knob::tick (float)
{
    const float n = param.getValue();
    if (exactlyEqual (n, lastNorm) && lastMode == ui.mode()) return;
    lastNorm = n;  lastMode = ui.mode();
    repaint();
}

void Knob::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    const auto& sk = ui.skin;
    const float n = param.getValue(), sweep = degreesToRadians (135.0f), k = spec.r / 45.6f;

    // marcas
    if (spec.ticks != none)
    {
        const int count = spec.ticks == fine ? 60 : 12;
        for (int i = 0; i <= count; ++i)
        {
            const bool major = i % (count / 4) == 0 && i != 0 && i != count;
            const float an = -sweep + 2.0f * sweep * (float) i / (float) count;
            const float r0 = spec.arcR + 5.5f, r1 = r0 + (spec.ticks == fine ? (major ? 7.0f : 4.0f) : (major ? 6.5f : 4.5f));
            g.setColour (a (t.tick, major ? 1.0f : 0.62f));
            g.drawLine (spec.x + r0 * std::sin (an), spec.y - r0 * std::cos (an), spec.x + r1 * std::sin (an), spec.y - r1 * std::cos (an), major ? 1.3f : 1.0f);
        }
    }
    // arco
    auto arc = [&] (float a0, float a1, float w, Colour c)
    {
        if (a1 - a0 < 0.005f) return;
        Path p;  p.addCentredArc (spec.x, spec.y, spec.arcR, spec.arcR, 0, a0, a1, true);
        g.setColour (c);  g.strokePath (p, PathStrokeType (w));
    };
    const float at = -sweep + 2.0f * sweep * n;
    const auto hue = spec.secondHue ? t.arc2 : t.arc;
    arc (-sweep, sweep, spec.arcW, t.arcOff);
    const float lo = -sweep, hi = at;
    for (float w : { 4.6f, 3.0f, 2.0f }) arc (lo, hi, spec.arcW * w * 0.62f, a (hue, t.dark ? 0.13f : 0.07f));
    arc (lo, hi, spec.arcW, hue);

    // puntero
    {
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::rotation (at).translated (spec.x, spec.y));
        const Rectangle<float> bar (-2.3f * k, -33.0f * k, 4.6f * k, 16.0f * k);
        if (t.dark) for (float e : { 4.0f, 2.0f }) { g.setColour (a (t.pointer, 0.16f)); g.fillRoundedRectangle (bar.expanded (e * k), 3.0f * k); }
        else        { g.setColour (t.pointerEdge);  g.fillRoundedRectangle (bar.expanded (1.0f), 1.6f); }
        g.setColour (t.pointer);  g.fillRoundedRectangle (bar, 1.0f);
        g.setColour (t.dark ? a (t.pointer, 0.9f) : Colour (0xffffd9e6));
        g.fillRoundedRectangle (-1.4f * k, -41.5f * k, 2.8f * k, 5.0f * k, 0.8f);
    }

    sk.text (g, spec.title, spec.x, spec.titleY, spec.titlePx, t.text, Justification::centred, true);
    const bool showSub = spec.sub[0] != 0 && ! (hover || dragging);
    if (String (spec.sub) == "% Wet") sk.text (g, param.getCurrentValueAsText() + "% Wet", spec.x, spec.valueY, spec.valuePx, t.dim);
    else if (showSub)                 sk.text (g, spec.sub, spec.x, spec.valueY, spec.valuePx, t.dim);
    else                              sk.text (g, valueText(), spec.x, spec.valueY, spec.valuePx, t.value, Justification::centred, true);
    if (spec.lo[0] != 0)
    {
        sk.text (g, spec.lo, spec.x - spec.loHiDx, spec.loHiY, 12.0f, t.dim);
        sk.text (g, spec.hi, spec.x + spec.loHiDx, spec.loHiY, 12.0f, t.dim);
    }
}

//============================================================================== Button
Button::Button (Shared& s, Rectangle<float> r, std::function<String()> l, std::function<bool()> on, std::function<void()> c, float size, Icon i)
    : RackItem (s), area (r), label (std::move (l)), lit (std::move (on)), click (std::move (c)), px (size), icon (i)
{
    place (r.expanded (7.0f));
    setMouseCursor (MouseCursor::PointingHandCursor);
    setTitle (label());
}

void Button::mouseUp (const MouseEvent& e)
{
    const bool hit = down && getLocalBounds().contains (e.getPosition());
    down = false;
    repaint();
    if (hit) click();
}

std::unique_ptr<AccessibilityHandler> Button::createAccessibilityHandler()
{
    return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::button,
                                                   AccessibilityActions().addAction (AccessibilityActionType::press, [this] { click(); }));
}

void Button::tick (float)
{
    if (shown) setVisible (shown());
    const auto key = label() + (lit() ? "1" : "0") + String (ui.mode());
    if (key != lastKey) { lastKey = key; repaint(); }
}

void Button::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    const bool l = lit();
    Skin::button (g, area, t, l, hover, down);
    const float cx = area.getCentreX(), cy = area.getCentreY();
    const auto c = l ? Colours::white : hover ? t.text : t.text.interpolatedWith (t.dim, 0.35f);
    if (icon == noIcon) { ui.skin.text (g, label(), cx, cy, px, c, Justification::centred, true); return; }

    g.setColour (c);
    const PathStrokeType pen (1.6f, PathStrokeType::curved, PathStrokeType::rounded);
    const auto tr = AffineTransform::translation (cx, cy);
    Path p;
    switch (icon)
    {
        case prev:  p.startNewSubPath (3, -5.5f);   p.lineTo (-3, 0);  p.lineTo (3, 5.5f);   break;
        case next:  p.startNewSubPath (-3, -5.5f);  p.lineTo (3, 0);   p.lineTo (-3, 5.5f);  break;
        case menu:  for (float d : { -5.0f, 0.0f, 5.0f }) { p.startNewSubPath (-7, d); p.lineTo (7, d); }  break;
        case save:
            p.startNewSubPath (-7, -7);  p.lineTo (4.5f, -7);  p.lineTo (7, -4.5f);  p.lineTo (7, 7);  p.lineTo (-7, 7);  p.closeSubPath();
            p.addRectangle (-3.6f, -7, 6.4f, 4.4f);  p.addRectangle (-4, 1.2f, 8, 5.8f);  break;
        case open:
            p.startNewSubPath (-7.5f, 6);  p.lineTo (-7.5f, -6);  p.lineTo (-2.5f, -6);  p.lineTo (-1, -4);  p.lineTo (5.5f, -4);  p.lineTo (5.5f, -1.5f);
            p.startNewSubPath (-7.5f, 6);  p.lineTo (-4.8f, -1.5f);  p.lineTo (8, -1.5f);  p.lineTo (5.4f, 6);  p.closeSubPath();  break;
        case gear:
        {
            Path q;  q.setUsingNonZeroWinding (false);
            q.addEllipse (-6, -6, 12, 12);  q.addEllipse (-2.7f, -2.7f, 5.4f, 5.4f);
            g.fillPath (q, tr);
            for (int i = 0; i < 8; ++i)
            {
                Path tooth;  tooth.addRoundedRectangle (-1.9f, -8.4f, 3.8f, 3.6f, 0.8f);
                g.fillPath (tooth, AffineTransform::rotation ((float) i * MathConstants<float>::pi * 0.25f).followedBy (tr));
            }
            return;
        }
        case noIcon: break;
    }
    g.strokePath (p, pen, tr);
}

//============================================================================== Slide
Slide::Slide (Shared& s, const char* p, Rectangle<float> r) : RackItem (s), pid (p), area (r)
{
    place (r.expanded (8.0f));
    setMouseCursor (MouseCursor::PointingHandCursor);
    pos = ui.on (pid) ? 1.0f : 0.0f;
}
void Slide::tick (float dt)
{
    const float p = approach (pos, ui.on (pid) ? 1.0f : 0.0f, dt, 18.0f);
    if (! exactlyEqual (p, pos) || lastMode != ui.mode()) { pos = p; lastMode = ui.mode(); repaint(); }
}
void Slide::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    const float rad = area.getHeight() * 0.5f;
    g.setColour (t.dark ? Colour (0xff16090f) : Colour (0xff4b0a24));  g.fillRoundedRectangle (area, rad);
    g.setColour (a (t.btnEdge, 0.7f));                                 g.drawRoundedRectangle (area, rad, 1.0f);
    const float x = area.getX() + rad + (area.getWidth() - 2 * rad) * pos, y = area.getCentreY();
    if (pos > 0) for (float r : { 14.0f, 11.5f }) { g.setColour (a (t.litGlow, pos * 0.6f)); g.fillEllipse (x - r, y - r, 2 * r, 2 * r); }
    const float r = rad - 1.8f;
    g.setColour (t.tick.interpolatedWith (Colour (0xffff7fb4), pos));  g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
}

//============================================================================== PresetBox
PresetBox::PresetBox (Shared& s) : RackItem (s) { place ({ 394, 90, 324, 35 }); setTitle ("Presets"); setMouseCursor (MouseCursor::PointingHandCursor); }
void PresetBox::tick (float) { const auto k = ui.proc.presetName + String (ui.mode()); if (k != lastKey) { lastKey = k; repaint(); } }
void PresetBox::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    const Rectangle<float> r (397, 93, 319, 29);
    Path p;  p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 5, 5, true, false, true, false);
    g.setColour (t.field);              g.fillPath (p);
    g.setColour (a (t.btnEdge, 0.45f)); g.strokePath (p, PathStrokeType (1.0f));
    g.reduceClipRegion (Rectangle<int> (400, 93, 312, 29));
    ui.skin.text (g, "Preset: " + ui.proc.presetName, 409, 107.5f, 15.0f, t.fieldText, Justification::left);
}
void PresetBox::mouseDown (const MouseEvent&)
{
    PopupMenu m;
    m.addSectionHeader ("Factory");
    const auto& f = factoryPresets();
    for (int i = 0; i < (int) f.size(); ++i)
        m.addItem (f[(size_t) i].name, true, ui.proc.presetName == f[(size_t) i].name, [this, i] { ui.proc.applyFactoryPreset (i); });
    if (const auto files = UserPresets::list(); ! files.isEmpty())
    {
        m.addSectionHeader ("User");
        for (const auto& file : files)
            m.addItem (file.getFileNameWithoutExtension(), true, ui.proc.presetName == file.getFileNameWithoutExtension(), [this, file] { ui.proc.loadUserPreset (file); });
    }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*this).withMinimumWidth (getScreenBounds().getWidth()).withDeletionCheck (*this));
}

//============================================================================== GlueMeter
GlueMeter::GlueMeter (Shared& s) : RackItem (s) { place ({ 96, 398, 112, 86 }); setInterceptsMouseClicks (false, false); setTitle ("Glue reduction"); }
void GlueMeter::tick (float dt)
{
    setVisible (ui.mode() == 1);
    const float now = ui.proc.engine.telemetry.glueDb.load (std::memory_order_relaxed);
    db = now > db ? now : jmax (now, db - dt * 1.5f);
    const int key = roundToInt (db * 40.0f) + (ui.on (id::glue) ? 1000 : 0);
    if (key != lastKey) { lastKey = key; repaint(); }
}
void GlueMeter::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    ui.skin.text (g, "VCA BUS COMP", 152, 407, 11.0f, t.dim);
    for (int i = 0; i < 5; ++i)
    {
        const float v = jlimit (0.0f, 1.0f, (db - 0.2f * (float) i) / 0.18f);
        const Rectangle<float> r (121.0f + 13.0f * (float) i, 462, 10, 4);
        g.setColour (t.segOff.brighter (0.1f));  g.fillRoundedRectangle (r, 1.2f);
        if (v > 0.02f) { g.setColour (a (t.arc, 0.25f * v)); g.fillRoundedRectangle (r.expanded (2.0f), 2.5f); g.setColour (a (t.arc, v)); g.fillRoundedRectangle (r, 1.2f); }
    }
    ui.skin.text (g, "0", 121, 476, 10.5f, t.dim, Justification::left);
    ui.skin.text (g, "-1 dB", 183, 476, 10.5f, t.dim, Justification::right);
}

//============================================================================== StatusBar
StatusBar::StatusBar (Shared& s) : RackItem (s) { place ({ 60, 657, 1224, 25 }); setTitle ("Status"); }
String StatusBar::modeText() const
{
    if (ui.proc.getTotalNumOutputChannels() < 2) return "MONO";
    const int l = roundToInt (ui.proc.value (id::link));
    return l == 0 ? String ("DUAL MONO") : "STEREO LINKED (" + String (l) + "%)";
}
void StatusBar::tick (float dt)
{
    if ((wait -= dt) <= 0) { wait = 0.5f; cpu = (float) ui.proc.cpuLoad(); }
    const auto k = modeText() + String (ui.mode()) + String (ui.index (id::os)) + String ((int) ui.on (id::hq)) + String (ui.proc.getLatencySamples()) + String (cpu, 1);
    if (k != lastKey) { lastKey = k; repaint(); }
}
void StatusBar::mouseMove (const MouseEvent& e)
{
    const bool over = canvas (e.position).x < 240.0f;
    setMouseCursor (over ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    setTooltip (over ? "Stereo link: 100% / 50% / dual mono" : "");
}
void StatusBar::mouseDown (const MouseEvent& e)
{
    if (canvas (e.position).x > 240.0f) return;
    const float l = ui.proc.value (id::link);
    ui.set (id::link, l > 75.0f ? 50.0f : l > 0.0f ? 0.0f : 100.0f);
}
void StatusBar::paint (Graphics& g)
{
    toCanvas (g);
    const auto& t = ui.th();
    const auto& sk = ui.skin;
    float x = 70;
    auto item = [&] (const String& name, const String& v, bool last)
    {
        sk.text (g, name, x, 669.5f, 12.0f, t.dim, Justification::left);
        x += sk.width (name, 12.0f) + 4.0f;
        sk.text (g, v, x, 669.5f, 12.0f, t.text, Justification::left, true);
        x += sk.width (v, 12.0f, true) + 14.0f;
        if (! last) { g.setColour (a (t.dim, 0.4f)); g.fillRect (x, 662.0f, 1.0f, 15.0f); x += 14.0f; }
    };
    item ("MODE:", modeText(), false);
    item ("OVERSAMPLING:", String (2 << ui.index (id::os)) + "x (" + (ui.on (id::hq) ? "LINEAR PHASE" : "LOW LATENCY") + ")", false);
    item ("LATENCY:", String (ui.proc.getLatencySamples()) + " samples", false);
    item ("CPU:", String (cpu, 1) + "%", true);
    sk.text (g, "RICH AUDIO / THE HEADQUARTERS", 1273, 669.5f, 12.0f, t.dim, Justification::right);
}
} // namespace rich
