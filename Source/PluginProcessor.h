#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Presets.h"
#include "dsp/ClipperEngine.h"

namespace rich::id
{
inline constexpr const char *input = "input", *ceiling = "ceiling", *knee = "softknee", *curve = "curve", *sat = "saturation",
                            *output = "output", *os = "oversampling", *hq = "hq", *autoCeiling = "autoceiling", *ceilingLink = "ceilinglink",
                            *dither = "dither", *bits = "ditherbits", *shape = "noiseshape", *wet = "wetdry", *link = "stereolink",
                            *mode = "mode", *glue = "glue", *bypass = "bypass";
}

class RichClipperProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    RichClipperProcessor();
    ~RichClipperProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void reset() override                                       { engine.reset(); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    using juce::AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (rich::id::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                             { return true; }
    const juce::String getName() const override                 { return "RICH CLIPPER"; }
    bool acceptsMidi() const override                           { return false; }
    bool producesMidi() const override                          { return false; }
    double getTailLengthSeconds() const override                { return 0.0; }
    int getNumPrograms() override                               { return 1; }
    int getCurrentProgram() override                            { return 0; }
    void setCurrentProgram (int) override                       {}
    const juce::String getProgramName (int) override            { return "Default"; }
    void changeProgramName (int, const juce::String&) override  {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==============================================================================
    rich::Settings readSettings() const noexcept;
    float value (const char* paramId) const noexcept            { return apvts.getRawParameterValue (paramId)->load(); }
    /** Cambia un parámetro desde la GUI avisando al host (graba automatización). */
    void setFromGui (const char* paramId, float plainValue);

    // Deshacer / rehacer: guarda fotos completas de los parámetros antes de cada gesto.
    void rememberForUndo();
    void undo();
    void redo();
    bool canUndo() const noexcept                               { return ! undoStack.empty(); }
    bool canRedo() const noexcept                               { return ! redoStack.empty(); }

    // Presets
    void applyFactoryPreset (int index);
    bool loadUserPreset (const juce::File&);
    bool saveUserPreset (const juce::File&);
    void resetToDefault();
    juce::String presetName { "Init" };
    void stepPreset (int delta);          // flechas < >

    juce::AudioProcessorValueTreeState apvts;
    rich::ClipperEngine engine;

    double cpuLoad() const noexcept { return loadMeasurer.getLoadAsPercentage(); }
    float uiScale = 0.85f;                // se guarda con la sesión

private:
    struct Snapshot { std::vector<float> values; juce::String name; };
    Snapshot takeSnapshot() const;
    void restore (const Snapshot&);
    void applySettings (const rich::Settings&);
    void run (juce::AudioBuffer<float>&, bool forceBypass) noexcept;
    void timerCallback() override;

    std::vector<Snapshot> undoStack, redoStack;
    std::array<std::atomic<float>*, 18> raw {};
    juce::AudioProcessLoadMeasurer loadMeasurer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RichClipperProcessor)
};
