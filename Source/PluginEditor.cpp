#include "PluginEditor.h"

using namespace juce;
namespace id = rich::id;
using rich::Knob;

RichClipperEditor::Look::Look()
{
    setColour (PopupMenu::backgroundColourId,            Colour (0xff1d1318));
    setColour (PopupMenu::textColourId,                  Colour (0xffece6e9));
    setColour (PopupMenu::headerTextColourId,            Colour (0xffa3969d));
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xffb42d66));
    setColour (PopupMenu::highlightedTextColourId,       Colours::white);
    setColour (TooltipWindow::backgroundColourId,        Colour (0xff1d1318));
    setColour (TooltipWindow::textColourId,              Colour (0xffece6e9));
    setColour (TooltipWindow::outlineColourId,           Colour (0xff5b4853));
}

//==============================================================================
RichClipperEditor::Backdrop::Backdrop (rich::Shared& s) : RackItem (s)
{
    setBounds (0, 0, rich::Skin::W, rich::Skin::H);
    setOpaque (true);
    setBufferedToImage (true);
    setInterceptsMouseClicks (false, false);
}
void RichClipperEditor::Backdrop::tick (float) { if (lastMode != ui.mode()) { lastMode = ui.mode(); repaint(); } }
void RichClipperEditor::Backdrop::paint (Graphics& g)
{
    ui.skin.prepare (g.getInternalContext().getPhysicalPixelScaleFactor());
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (ui.skin.background (ui.mode()), getLocalBounds().toFloat());

    toCanvas (g);
    const auto& t = ui.th();
    const auto& sk = ui.skin;
    auto title = [&] (const char* s, float x, float y) { sk.text (g, s, x, y, 13.0f, t.text, Justification::centred, true); };
    auto sub   = [&] (const char* s, float x, float y) { sk.text (g, s, x, y, 12.0f, t.dim); };
    title ("CLIP CURVE", 153, 545);
    title ("OVERSAMPLING", 1188, 372);
    title ("DITHER", 1143, 449);
    title ("SHAPE", 1231, 449);
    sub ("Noise Shape", 1231, 499);
    title ("CEILING LINK", 1230, 568.5f);
}

//==============================================================================
rich::Button& RichClipperEditor::button (Rectangle<float> r, std::function<String()> label, std::function<bool()> lit, std::function<void()> click,
                                         const String& tip, float px, rich::Button::Icon icon)
{
    auto& b = add<rich::Button> (r, std::move (label), std::move (lit), std::move (click), px, icon);
    b.setTooltip (tip);
    return b;
}

static std::function<String()> txt (const char* s) { return [s] { return String (s); }; }
static bool never() { return false; }

void RichClipperEditor::buildHeader()
{
    auto& s = shared;
    using B = rich::Button;
    auto toggle = [&] (Rectangle<float> r, const char* label, const char* pid, const char* tip)
    { button (r, txt (label), [&s, pid] { return s.on (pid); }, [&s, pid] { s.set (pid, s.on (pid) ? 0.0f : 1.0f); }, tip, 12.5f); };

    // Selector A/B
    button ({ 298, 93, 30, 29 }, txt ("A"), [&s] { return s.mode() == 0; }, [&s] { if (s.mode() != 0) s.set (id::mode, 0); }, "Mode A: Club", 14.0f);
    button ({ 332, 93, 30, 29 }, txt ("B"), [&s] { return s.mode() == 1; }, [&s] { if (s.mode() != 1) s.set (id::mode, 1); }, "Mode B: Dark, with Glue", 14.0f);

    add<rich::PresetBox>();
    button ({ 717, 93, 26, 29 }, txt ("Previous preset"), never, [this] { proc.stepPreset (-1); }, "Previous preset", 13, B::prev);
    button ({ 745, 93, 26, 29 }, txt ("Next preset"), never, [this] { proc.stepPreset (1); }, "Next preset", 13, B::next);
    button ({ 781, 93, 28, 29 }, txt ("Save preset"), never, [this] { savePreset(); }, "Save preset", 13, B::save);
    button ({ 812, 93, 28, 29 }, txt ("Load preset"), never, [this] { openPreset(); }, "Load preset", 13, B::open);
    menuButton = &button ({ 850, 93, 30, 29 }, txt ("Menu"), never, [this] { mainMenu(); }, "Menu", 13, B::menu);
    toggle ({ 903, 93, 30, 29 }, "HQ", id::hq, "HQ: linear-phase oversampling. Off: low latency");
    button ({ 942, 93, 120, 29 }, [&s] { return "OVERSAMPLING: " + String (2 << s.index (id::os)) + "x"; }, never,
            [&s] { s.set (id::os, (float) ((s.index (id::os) + 1) % 4)); }, "Next oversampling factor", 12.0f);
    toggle ({ 1072, 93, 90, 29 }, "AUTO CEILING", id::autoCeiling, "Keeps peaks, including inter-sample peaks, under the ceiling");
    toggle ({ 1171, 93, 58, 29 }, "BYPASS", id::bypass, "Bypass");
    gearButton = &button ({ 1238, 93, 30, 29 }, txt ("Settings"), never, [this] { settingsMenu(); }, "Settings", 13, B::gear);
}

void RichClipperEditor::buildLeft()
{
    auto& s = shared;
    //              id            título          sub      lo       hi       x       y       r      arcR  arcW   marcas        tY   tPx  vY   vPx  dx  loHiY  hue   bip
    add<Knob> (Knob::Spec { id::input,   "INPUT GAIN", "",      "-18",   "+18",  150.4f, 259.4f, 45.6f, 52.4f, 4.8f, Knob::fine,   177, 14.5f, 325, 14.5f, 52, 307, false, true });
    add<Knob> (Knob::Spec { id::ceiling, "CEILING",    "",      "-18",   "0",    306.2f, 259.4f, 45.6f, 52.4f, 4.8f, Knob::fine,   177, 14.5f, 325, 14.5f, 52, 307, true,  false });
    add<Knob> (Knob::Spec { id::knee,    "SOFT KNEE",  "",      "0%",    "100%", 306.6f, 441.4f, 35.6f, 42.0f, 4.4f, Knob::coarse, 373, 14.5f, 497, 14.5f, 47, 483, false, false });
    add<Knob> (Knob::Spec { id::sat,     "SATURATION", "SHAPE", "",      "",     306.2f, 587.6f, 22.6f, 28.2f, 3.8f, Knob::none,   545, 13.0f, 625, 12.0f, 20, 610, false, false });

    const char* names[] { "HARD", "SOFT", "QUINTIC", "CLIP" };
    const char* tipsText[] { "Hard: straight clipping", "Soft: rounded tanh knee", "Quintic: smooth polynomial knee", "Clip: 2:1 knee into the ceiling" };
    for (int i = 0; i < 4; ++i)
        button ({ i % 2 == 0 ? 78.0f : 158.5f, i < 2 ? 561.5f : 600.0f, 70, 27 }, txt (names[i]), [&s, i] { return s.index (id::curve) == i; },
                [&s, i] { s.set (id::curve, (float) i); }, tipsText[i], 13.0f);

    auto inB = [&s] { return s.mode() == 1; };
    button ({ 121, 422, 62, 27 }, txt ("GLUE"), [&s] { return s.on (id::glue); }, [&s] { s.set (id::glue, s.on (id::glue) ? 0.0f : 1.0f); },
            "Glue: VCA bus compressor after the clipper, 1 dB maximum", 13.0f).shown = inB;
    add<rich::GlueMeter>();
}

void RichClipperEditor::buildRight()
{
    auto& s = shared;
    add<Knob> (Knob::Spec { id::output, "OUTPUT GAIN", "",      "-18", "+18", 1188.0f, 259.4f, 45.6f, 52.4f, 4.8f, Knob::coarse, 177, 14.5f, 325, 14.5f, 50, 307, false, true });
    add<Knob> (Knob::Spec { id::wet,    "WET / DRY",   "% Wet", "",    "",    1143.0f, 588.0f, 22.6f, 28.2f, 3.8f, Knob::none,   545, 13.0f, 625, 12.0f, 20, 610, true,  false });

    const char* f[] { "2x", "4x", "8x", "16x" };
    for (int i = 0; i < 4; ++i)
        button ({ 1110.0f + 39.2f * (float) i, 388, 38, 27 }, txt (f[i]), [&s, i] { return s.index (id::os) == i; }, [&s, i] { s.set (id::os, (float) i); }, "Oversampling", 13.5f);

    button ({ 1110, 463.5f, 32, 24 }, txt ("On"),  [&s] { return s.on (id::dither); },   [&s] { s.set (id::dither, 1); }, "Dither: only on the last plugin before export", 12.5f);
    button ({ 1144, 463.5f, 32, 24 }, txt ("Off"), [&s] { return ! s.on (id::dither); }, [&s] { s.set (id::dither, 0); }, "No dither", 12.5f);
    button ({ 1110, 491, 32, 17 }, txt ("16-bit"), [&s] { return ! s.on (id::bits); }, [&s] { s.set (id::bits, 0); }, "Dither to 16-bit", 9.5f);
    button ({ 1144, 491, 32, 17 }, txt ("24-bit"), [&s] { return s.on (id::bits); },   [&s] { s.set (id::bits, 1); }, "Dither to 24-bit", 9.5f);
    button ({ 1206, 463.5f, 50, 24 }, [&s] { const char* n[] { "None", "Light", "Strong" }; return String (n[jlimit (0, 2, s.index (id::shape))]); },
            [&s] { return s.index (id::shape) > 0 && s.on (id::dither); }, [&s] { s.set (id::shape, (float) ((s.index (id::shape) + 1) % 3)); }, "Noise shaping for the dither", 12.5f);
    add<rich::Slide> (id::ceilingLink, Rectangle<float> (1208, 582.5f, 44, 22))
        .setTooltip ("On: the limit follows Output Gain. Off: the limit stays at Ceiling");
}

//==============================================================================
void RichClipperEditor::savePreset()
{
    const auto dir = rich::UserPresets::folder();
    dir.createDirectory();
    chooser = std::make_unique<FileChooser> ("Save preset", dir.getChildFile (String ("My preset") + rich::UserPresets::extension), String ("*") + rich::UserPresets::extension);
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [safe = SafePointer<RichClipperEditor> (this)] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult() != File()) safe->proc.saveUserPreset (fc.getResult().withFileExtension (rich::UserPresets::extension));
    });
}

void RichClipperEditor::openPreset()
{
    chooser = std::make_unique<FileChooser> ("Load preset", rich::UserPresets::folder(), String ("*") + rich::UserPresets::extension);
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<RichClipperEditor> (this)] (const FileChooser& fc)
    {
        if (safe != nullptr && fc.getResult().existsAsFile()) safe->proc.loadUserPreset (fc.getResult());
    });
}

void RichClipperEditor::mainMenu()
{
    PopupMenu m;
    m.addItem ("Undo", proc.canUndo(), false, [this] { proc.undo(); });
    m.addItem ("Redo", proc.canRedo(), false, [this] { proc.redo(); });
    m.addSeparator();
    m.addItem ("Reset to Init", [this] { proc.resetToDefault(); });
    m.addItem ("Show presets folder", [] { rich::UserPresets::folder().createDirectory(); rich::UserPresets::folder().revealToUser(); });
    m.addSeparator();
    m.addItem ("RICH CLIPPER " JucePlugin_VersionString, false, false, nullptr);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*menuButton).withDeletionCheck (*this));
}

void RichClipperEditor::settingsMenu()
{
    PopupMenu m, size, link;
    for (int pc : { 60, 70, 85, 100, 115, 130, 150 })
        size.addItem (String (pc) + " %", true, std::abs (proc.uiScale * 100.0f - (float) pc) < 1.0f,
                      [this, pc] { setSize (roundToInt ((float) rich::Skin::W * (float) pc * 0.01f), roundToInt ((float) rich::Skin::H * (float) pc * 0.01f)); });
    for (int pc : { 100, 75, 50, 25, 0 })
        link.addItem (pc == 0 ? String ("Dual mono") : String (pc) + " %", true, roundToInt (proc.value (id::link)) == pc, [this, pc] { shared.set (id::link, (float) pc); });
    m.addSubMenu ("Window size", size);
    m.addSubMenu ("Stereo link", link);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (*gearButton).withDeletionCheck (*this));
}

//==============================================================================
RichClipperEditor::RichClipperEditor (RichClipperProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      vblank (this, [this] (double now)
      {
          const float dt = lastTime > 0.0 ? (float) jlimit (0.001, 0.05, now - lastTime) : 0.016f;
          lastTime = now;
          advance (dt);
      })
{
    setLookAndFeel (&look);
    setOpaque (true);
    addAndMakeVisible (panel);
    panel.setInterceptsMouseClicks (false, true);
    panel.setSize (rich::Skin::W, rich::Skin::H);

    add<Backdrop>();
    buildHeader();
    buildLeft();
    add<rich::ScreenView>();
    buildRight();
    add<rich::StatusBar>();

    const float scale = proc.uiScale;
    setResizable (true, true);
    setResizeLimits (624, 314, 2496, 1256);
    getConstrainer()->setFixedAspectRatio ((double) rich::Skin::W / (double) rich::Skin::H);
    setSize (roundToInt ((float) rich::Skin::W * scale), roundToInt ((float) rich::Skin::H * scale));
    advance (0.016f);
}

RichClipperEditor::~RichClipperEditor() { setLookAndFeel (nullptr); }

void RichClipperEditor::resized()
{
    const float s = (float) getWidth() / (float) rich::Skin::W;
    proc.uiScale = s;
    panel.setTransform (AffineTransform::scale (s));
}

void RichClipperEditor::advance (float dt) { for (auto& i : items) i->tick (dt); }
