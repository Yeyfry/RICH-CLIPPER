#pragma once
#include "Controls.h"
#include <vector>

namespace rich
{
/** Pantalla central: medidor GR/nivel, curva de transferencia, forma de onda y lecturas. */
class ScreenView final : public RackItem
{
public:
    explicit ScreenView (Shared&);
    void paint (juce::Graphics&) override;
    void tick (float dt) override;
    void mouseDown (const juce::MouseEvent&) override { resetHolds(); }     // clic = reiniciar máximos
private:
    static constexpr int columns = 537;
    void paintMeter (juce::Graphics&) const;
    void paintPlot (juce::Graphics&) const;
    void paintNumbers (juce::Graphics&) const;
    void resetHolds() { heldPeak = heldRms = -100.0f; heldGr = 0.0f; }

    std::vector<WaveColumn> wave;  int head = 0;
    float level[2] { -100, -100 }, red[2] { 0, 0 }, dot = 0;
    float peak = -100, peakHold = 0, rms = -100, grMax = 0, grHold = 0;
    float heldPeak = -100, heldRms = -100, heldGr = 0;
    juce::String lastKey;
};
} // namespace rich
