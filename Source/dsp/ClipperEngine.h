#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include "ClipCore.h"
#include "OutputStage.h"

namespace rich
{
struct Settings
{
    float inputDb = 0, ceilingDb = -0.2f, knee = 0, saturation = 0, outputDb = 0, wet = 100, link = 100;
    int   curve = hard, oversampling = 1;                 // 0..3 = 2x 4x 8x 16x
    bool  hq = true, autoCeiling = true, ceilingLink = true;
    bool  dither = false;  int ditherBits = 24, noiseShape = 0;
    bool  modeB = false, glue = false, bypass = false;
};

/** Una columna de la forma de onda: lo que entra al clipper, lo que sale y cuánto recortó. */
struct WaveColumn { float inMin, inMax, outMin, outMax, reductionDb; };

/** Todo lo que la interfaz puede leer. El motor escribe, la GUI recoge; nada va en sentido contrario. */
struct Telemetry
{
    std::atomic<float> level[2] { 0.0f, 0.0f };           // pico de salida acumulado
    std::atomic<float> drive { 0.0f };                    // pico que entra al clipper
    std::atomic<float> reduction[2] { 0.0f, 0.0f };       // dB recortados (>= 0), acumulado
    std::atomic<float> rms { 0.0f };                      // RMS de salida, 300 ms
    std::atomic<float> glueDb { 0.0f };

    static void raise (std::atomic<float>& a, float v) noexcept
    {
        auto cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    }

    bool popColumn (WaveColumn& c) noexcept
    {
        const auto r = fifo.read (1);
        if (r.blockSize1 < 1) return false;
        c = columns[(size_t) r.startIndex1];
        return true;
    }
    void pushColumn (const WaveColumn& c) noexcept
    {
        const auto w = fifo.write (1);
        if (w.blockSize1 > 0) columns[(size_t) w.startIndex1] = c;
    }
private:
    juce::AbstractFifo fifo { 1024 };
    std::array<WaveColumn, 1024> columns {};
};

/*  in -> [2x..16x] -> Input -> Saturation -> CLIP (techo) -> Glue (solo modo B) -> Output -> Wet/Dry
       -> [decimación] -> Auto Ceiling -> Dither -> Bypass -> out                                    */
class ClipperEngine
{
public:
    void prepare (double sampleRate, int maxBlock, int numChannels, const Settings&);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&) noexcept;
    int  getLatencySamples() const noexcept { return latency.load (std::memory_order_relaxed); }

    Telemetry telemetry;
    static constexpr float columnSeconds = 0.0075f;

private:
    using Smooth = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    using Over   = juce::dsp::Oversampling<float>;
    static int filterIndex (const Settings& s) noexcept { return (s.hq ? 0 : 4) + juce::jlimit (0, 3, s.oversampling); }

    void setTargets (const Settings&, bool snap) noexcept;
    void selectFilter (int) noexcept;
    void processChunk (float* const*, int, const Settings&) noexcept;
    void processCore (float* const*, int numFrames, int factor) noexcept;

    double sr = 44100.0;
    int maxChunk = 0, channels = 0, filter = 0, wanted = 0, muteLeft = 0;
    std::atomic<int> latency { 0 };

    std::array<std::unique_ptr<Over>, 8> os;              // 0-3 fase lineal, 4-7 latencia mínima
    Smooth inGain, ceiling, knee, sat, outGain, wet, link, glueOn, limitGain;
    std::array<Smooth, numCurves> curveMix;
    Smooth bypass, gate;

    ClipShape shape;  Saturator saturator;
    float lastC = -1, lastKnee = -1, lastSat = -1, ceilingDb = 0;
    std::array<OnePole, 2> evenDc, vcaDc;
    GlueComp glue;  float glueDb = 0, gluePeak = 0, glueGain = 1, glueStep = 0;
    TruePeakGuard guard;  Dither dither;

    juce::AudioBuffer<float> dry;  int dryWrite = 0, dryMask = 0;
    float rmsState = 0, rmsK = 0;
    WaveColumn col {};  int colCount = 0, colLength = 330;
    void resetColumn() noexcept { col = { 1.0e9f, -1.0e9f, 1.0e9f, -1.0e9f, 0.0f }; colCount = 0; }
};
} // namespace rich
