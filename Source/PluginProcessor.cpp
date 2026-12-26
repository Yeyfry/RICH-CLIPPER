#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;
namespace
{
constexpr const char* ids[] = { rich::id::input, rich::id::ceiling, rich::id::knee, rich::id::curve, rich::id::sat, rich::id::output,
                                rich::id::os, rich::id::hq, rich::id::autoCeiling, rich::id::ceilingLink, rich::id::dither, rich::id::bits,
                                rich::id::shape, rich::id::wet, rich::id::link, rich::id::mode, rich::id::glue, rich::id::bypass };

// Lo que un preset no toca: el bypass y la piel elegida.
bool isPresetParam (const char* i) { return i != rich::id::bypass && i != rich::id::mode; }

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using P = AudioParameterFloat;  using R = NormalisableRange<float>;
    auto dbText  = [] (float v, int) { if (std::abs (v) < 0.05f) v = 0.0f; return (v > 0 ? "+" : "") + String (v, 1); };
    auto intText = [] (float v, int) { return String (roundToInt (v)); };
    auto parse   = [] (const String& s) { return s.replaceCharacter (',', '.').retainCharacters ("0123456789.-").getFloatValue(); };
    auto attr = [parse] (const char* label, auto toText)
    { return AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (toText).withValueFromStringFunction (parse); };
    auto pid = [] (const char* s) { return ParameterID { s, 1 }; };

    R ceilingRange (-18.0f, 0.0f, 0.01f);
    ceilingRange.setSkewForCentre (-5.0f);          // más recorrido cerca de 0 dB

    AudioProcessorValueTreeState::ParameterLayout l;
    auto flag   = [&] (const char* i, const char* n, bool d) { l.add (std::make_unique<AudioParameterBool> (pid (i), n, d)); };
    auto choice = [&] (const char* i, const char* n, StringArray v, int d) { l.add (std::make_unique<AudioParameterChoice> (pid (i), n, v, d)); };
    auto pct    = [&] (const char* i, const char* n, float d) { l.add (std::make_unique<P> (pid (i), n, R (0, 100, 0.1f), d, attr ("%", intText))); };

    l.add (std::make_unique<P> (pid (rich::id::input), "Input Gain", R (-18, 18, 0.01f), 0.0f, attr ("dB", dbText)));
    l.add (std::make_unique<P> (pid (rich::id::ceiling), "Ceiling", ceilingRange, -0.2f, attr ("dB", dbText)));
    pct (rich::id::knee, "Soft Knee", 0);
    choice (rich::id::curve, "Clip Curve", { "Hard", "Soft", "Quintic", "Clip" }, 0);
    pct (rich::id::sat, "Saturation", 0);
    l.add (std::make_unique<P> (pid (rich::id::output), "Output Gain", R (-18, 18, 0.01f), 0.0f, attr ("dB", dbText)));
    choice (rich::id::os, "Oversampling", { "2x", "4x", "8x", "16x" }, 1);
    flag (rich::id::hq, "HQ (Linear Phase)", true);
    flag (rich::id::autoCeiling, "Auto Ceiling", true);
    flag (rich::id::ceilingLink, "Ceiling Link", true);
    flag (rich::id::dither, "Dither", false);
    choice (rich::id::bits, "Dither Depth", { "16-bit", "24-bit" }, 1);
    choice (rich::id::shape, "Noise Shape", { "None", "Light", "Strong" }, 0);
    pct (rich::id::wet, "Wet/Dry", 100);
    pct (rich::id::link, "Stereo Link", 100);
    choice (rich::id::mode, "Mode", { "A", "B" }, 0);
    flag (rich::id::glue, "Glue (Mode B)", false);
    flag (rich::id::bypass, "Bypass", false);
    return l;
}
} // namespace

RichClipperProcessor::RichClipperProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "RICHCLIPPER", createLayout())
{
    for (size_t i = 0; i < raw.size(); ++i) raw[i] = apvts.getRawParameterValue (ids[i]);
    startTimerHz (20);
}

RichClipperProcessor::~RichClipperProcessor() { stopTimer(); }

rich::Settings RichClipperProcessor::readSettings() const noexcept
{
    auto v = [this] (size_t i) { return raw[i]->load (std::memory_order_relaxed); };
    auto on = [&v] (size_t i) { return v (i) > 0.5f; };
    rich::Settings s;
    s.inputDb = v (0);  s.ceilingDb = v (1);  s.knee = v (2);  s.curve = roundToInt (v (3));  s.saturation = v (4);  s.outputDb = v (5);
    s.oversampling = roundToInt (v (6));  s.hq = on (7);  s.autoCeiling = on (8);  s.ceilingLink = on (9);
    s.dither = on (10);  s.ditherBits = on (11) ? 24 : 16;  s.noiseShape = roundToInt (v (12));
    s.wet = v (13);  s.link = v (14);  s.modeB = on (15);  s.glue = on (16);  s.bypass = on (17);
    return s;
}

bool RichClipperProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& out = l.getMainOutputChannelSet();
    return (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo()) && out == l.getMainInputChannelSet();
}

void RichClipperProcessor::prepareToPlay (double rate, int block)
{
    loadMeasurer.reset (rate, block);
    engine.prepare (rate, block, getTotalNumOutputChannels(), readSettings());
    setLatencySamples (engine.getLatencySamples());
}

void RichClipperProcessor::timerCallback()
{
    // El cambio 1x/2x/4x altera la latencia: se avisa al host desde el hilo de mensajes.
    if (getSampleRate() > 0.0 && engine.getLatencySamples() != getLatencySamples())
        setLatencySamples (engine.getLatencySamples());
}

void RichClipperProcessor::run (AudioBuffer<float>& b, bool forceBypass) noexcept
{
    ScopedNoDenormals noDenormals;
    AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer, b.getNumSamples());
    if (b.getNumChannels() == 0 || b.getNumSamples() == 0) return;
    auto s = readSettings();
    s.bypass = s.bypass || forceBypass;
    engine.process (b, s);
}

void RichClipperProcessor::processBlock (AudioBuffer<float>& b, MidiBuffer&)         { run (b, false); }
void RichClipperProcessor::processBlockBypassed (AudioBuffer<float>& b, MidiBuffer&) { run (b, true); }

//==============================================================================
void RichClipperProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presetName, nullptr);
    state.setProperty ("uiScale", uiScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void RichClipperProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        auto state = ValueTree::fromXml (*xml);
        presetName      = state.getProperty ("presetName", "Init").toString();
        uiScale         = jlimit (0.4f, 2.0f, (float) state.getProperty ("uiScale", 0.85f));
        apvts.replaceState (state);
    }
}

//==============================================================================
void RichClipperProcessor::setFromGui (const char* paramId, float plain)
{
    if (auto* p = apvts.getParameter (paramId))
    {
        const float n = p->convertTo0to1 (plain);
        if (approximatelyEqual (n, p->getValue())) return;
        p->beginChangeGesture();
        p->setValueNotifyingHost (n);
        p->endChangeGesture();
    }
}

RichClipperProcessor::Snapshot RichClipperProcessor::takeSnapshot() const
{
    Snapshot s { {}, presetName };
    for (auto* i : ids) s.values.push_back (value (i));
    return s;
}

void RichClipperProcessor::restore (const Snapshot& s)
{
    for (size_t i = 0; i < s.values.size(); ++i) setFromGui (ids[i], s.values[i]);
    presetName = s.name;
}

void RichClipperProcessor::rememberForUndo()
{
    auto s = takeSnapshot();
    redoStack.clear();
    if (! undoStack.empty() && undoStack.back().values == s.values) return;
    undoStack.push_back (std::move (s));
    if (undoStack.size() > 100) undoStack.erase (undoStack.begin());
}

void RichClipperProcessor::undo()
{
    const auto now = takeSnapshot();
    while (! undoStack.empty() && undoStack.back().values == now.values) undoStack.pop_back();   // gestos sin cambio
    if (undoStack.empty()) return;
    redoStack.push_back (now);
    const auto s = undoStack.back(); undoStack.pop_back();
    restore (s);
}

void RichClipperProcessor::redo()
{
    if (redoStack.empty()) return;
    undoStack.push_back (takeSnapshot());
    const auto s = redoStack.back(); redoStack.pop_back();
    restore (s);
}

void RichClipperProcessor::applySettings (const rich::Settings& s)
{
    auto f = [] (bool b) { return b ? 1.0f : 0.0f; };
    const float v[] = { s.inputDb, s.ceilingDb, s.knee, (float) s.curve, s.saturation, s.outputDb, (float) s.oversampling, f (s.hq),
                        f (s.autoCeiling), f (s.ceilingLink), f (s.dither), f (s.ditherBits == 24), (float) s.noiseShape, s.wet, s.link,
                        0, f (s.glue), 0 };
    static_assert (std::size (v) == std::size (ids));
    for (size_t i = 0; i < std::size (v); ++i)
        if (isPresetParam (ids[i])) setFromGui (ids[i], v[i]);
}

void RichClipperProcessor::applyFactoryPreset (int index)
{
    const auto& all = rich::factoryPresets();
    if (! isPositiveAndBelow (index, (int) all.size())) return;
    rememberForUndo();
    applySettings (all[(size_t) index].s);
    if (all[(size_t) index].s.glue) setFromGui (rich::id::mode, 1.0f);      // el Glue solo existe en el modo B
    presetName = all[(size_t) index].name;
}

void RichClipperProcessor::stepPreset (int delta)
{
    const auto& f = rich::factoryPresets();
    const auto files = rich::UserPresets::list();
    const int total = (int) f.size() + files.size();
    int now = -1;
    for (int i = 0; i < (int) f.size(); ++i) if (presetName == f[(size_t) i].name) now = i;
    for (int i = 0; now < 0 && i < files.size(); ++i) if (presetName == files[i].getFileNameWithoutExtension()) now = (int) f.size() + i;
    const int next = now < 0 ? 0 : (now + delta + total) % total;
    if (next < (int) f.size()) applyFactoryPreset (next);
    else                       loadUserPreset (files[next - (int) f.size()]);
}

void RichClipperProcessor::resetToDefault() { applyFactoryPreset (0); }

bool RichClipperProcessor::saveUserPreset (const File& f)
{
    XmlElement xml ("RICHPRESET");
    for (auto* i : ids)
        if (isPresetParam (i)) xml.setAttribute (i, (double) value (i));
    if (! f.getParentDirectory().createDirectory() || ! xml.writeTo (f)) return false;
    presetName = f.getFileNameWithoutExtension();
    return true;
}

bool RichClipperProcessor::loadUserPreset (const File& f)
{
    auto xml = parseXML (f);
    if (xml == nullptr || ! xml->hasTagName ("RICHPRESET")) return false;
    rememberForUndo();
    for (auto* i : ids)
        if (isPresetParam (i) && xml->hasAttribute (i)) setFromGui (i, (float) xml->getDoubleAttribute (i));
    presetName = f.getFileNameWithoutExtension();
    return true;
}

AudioProcessorEditor* RichClipperProcessor::createEditor()   { return new RichClipperEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter()            { return new RichClipperProcessor(); }
