#include "ClipperEngine.h"

namespace rich
{
namespace { constexpr double rampSec = 0.020, gateSec = 0.006; }
static float gainOf (float dB) noexcept { return std::pow (10.0f, dB * 0.05f); }

void ClipperEngine::prepare (double sampleRate, int maxBlock, int numChannels, const Settings& s)
{
    sr = sampleRate;
    maxChunk = juce::jlimit (16, 2048, maxBlock);
    channels = juce::jlimit (1, 2, numChannels);

    int maxLatency = 0;
    for (size_t i = 0; i < os.size(); ++i)
    {
        os[i] = std::make_unique<Over> ((size_t) channels, i % 4 + 1,
                                        i < 4 ? Over::filterHalfBandFIREquiripple : Over::filterHalfBandPolyphaseIIR, true, true);
        os[i]->initProcessing ((size_t) maxChunk);
        maxLatency = juce::jmax (maxLatency, juce::roundToInt (os[i]->getLatencyInSamples()));
    }
    const int size = juce::nextPowerOfTwo (maxLatency + TruePeakGuard::latency + maxChunk + 1);
    dry.setSize (channels, size);
    dryMask = size - 1;

    bypass.reset (sr, 0.015);
    gate.reset (sr, gateSec);
    limitGain.reset (sr, rampSec);
    guard.prepare (sr);
    glue.prepare (sr);
    rmsK = (float) (1.0 - std::exp (-1.0 / (0.300 * sr)));
    colLength = juce::jmax (1, juce::roundToInt (sr * columnSeconds));

    wanted = filterIndex (s);
    selectFilter (wanted);
    setTargets (s, true);
    gate.setCurrentAndTargetValue (1.0f);
    muteLeft = 0;
    reset();
}

void ClipperEngine::reset()
{
    dry.clear();  dryWrite = 0;
    for (auto& o : os) if (o != nullptr) o->reset();
    for (auto& p : evenDc) p.z = 0;
    for (auto& p : vcaDc)  p.z = 0;
    glue.reset();  glueDb = gluePeak = glueStep = 0;  glueGain = 1;
    guard.reset();  dither.reset();
    rmsState = 0;
    resetColumn();
}

void ClipperEngine::selectFilter (int index) noexcept
{
    filter = index;
    auto& o = *os[(size_t) filter];
    o.reset();
    const double osr = sr * (double) o.getOversamplingFactor();
    auto prep = [osr] (Smooth& v) { const float t = v.getTargetValue(); v.reset (osr, rampSec); v.setCurrentAndTargetValue (t); };
    for (auto* v : { &inGain, &ceiling, &knee, &sat, &outGain, &wet, &link, &glueOn }) prep (*v);
    for (auto& v : curveMix) prep (v);
    for (auto& p : evenDc) p.setCutoff (8.0, osr);
    for (auto& p : vcaDc)  p.setCutoff (8.0, osr);
    lastC = lastKnee = lastSat = -1;
    latency.store (juce::roundToInt (o.getLatencyInSamples()) + TruePeakGuard::latency, std::memory_order_relaxed);
}

void ClipperEngine::setTargets (const Settings& s, bool snap) noexcept
{
    auto put = [snap] (Smooth& v, float t) { if (snap) v.setCurrentAndTargetValue (t); else v.setTargetValue (t); };
    const float ce = gainOf (s.ceilingDb), go = gainOf (s.outputDb);
    put (inGain, gainOf (s.inputDb));
    put (ceiling, ce);
    put (knee, s.knee * 0.01f);
    put (sat, s.saturation * 0.01f);
    put (outGain, go);
    put (wet, s.wet * 0.01f);
    put (link, s.link * 0.01f);
    put (glueOn, s.modeB && s.glue ? 1.0f : 0.0f);
    for (int i = 0; i < numCurves; ++i) put (curveMix[(size_t) i], s.curve == i ? 1.0f : 0.0f);
    put (bypass, s.bypass ? 1.0f : 0.0f);
    // CEILING LINK: el límite acompaña a Output Gain; sin él, queda fijo en Ceiling. Nunca pasa de 0 dBFS.
    put (limitGain, juce::jmin (1.0f, s.ceilingLink ? ce * go : ce));
}

void ClipperEngine::process (juce::AudioBuffer<float>& buffer, const Settings& s) noexcept
{
    if (maxChunk == 0) return;
    wanted = filterIndex (s);
    setTargets (s, false);
    for (int pos = 0, total = buffer.getNumSamples(); pos < total;)
    {
        const int n = juce::jmin (maxChunk, total - pos);
        float* ptr[2] { buffer.getWritePointer (0) + pos, channels > 1 ? buffer.getWritePointer (1) + pos : nullptr };
        processChunk (ptr, n, s);
        pos += n;
    }
}

void ClipperEngine::processCore (float* const* io, int numFrames, int factor) noexcept
{
    const float invFactor = 1.0f / (float) factor;
    int sub = 0;
    float red[2] { 0, 0 }, drivePeak = 0;

    for (int i = 0; i < numFrames; ++i)
    {
        const float gi = inGain.getNextValue(), ce = ceiling.getNextValue(), kn = knee.getNextValue(), sa = sat.getNextValue(),
                    go = outGain.getNextValue(), mx = wet.getNextValue(), lk = link.getNextValue(), gl = glueOn.getNextValue();
        float w[numCurves];
        for (int k = 0; k < numCurves; ++k) w[k] = curveMix[(size_t) k].getNextValue();

        if (! juce::exactlyEqual (ce, lastC) || ! juce::exactlyEqual (kn, lastKnee))
        {
            shape.set (ce, kn);
            ceilingDb = toDb (ce);
        }
        if (! juce::exactlyEqual (ce, lastC) || ! juce::exactlyEqual (sa, lastSat)) saturator.set (ce, sa);
        lastC = ce;  lastKnee = kn;  lastSat = sa;

        auto clipTo = [&] (float m)
        {
            float y = 0.0f;
            for (int k = 0; k < numCurves; ++k) if (w[k] > 0.0f) y += w[k] * shape.magnitude (k, m);
            return juce::jmin (y, ce);
        };

        float x[2] {}, d[2] {}, y[2] {}, peak = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            x[c] = io[c][i];
            d[c] = x[c] * gi;
            if (sa > 0.0f)
            {
                const float e = saturator.evenPart (d[c]);
                d[c] = saturator.odd (d[c]) + e - evenDc[(size_t) c] (e);
            }
            peak = juce::jmax (peak, std::abs (d[c]));
        }

        const float linked = peak > 1.0e-9f ? clipTo (peak) / peak : 1.0f;
        for (int c = 0; c < channels; ++c)
        {
            const float m = std::abs (d[c]);
            float g = linked;
            if (lk < 1.0f && m > 1.0e-9f) g += (clipTo (m) / m - linked) * (1.0f - lk);
            y[c] = d[c] * g;
            if (g < 0.9999f && m > 1.0e-4f) red[c] = juce::jmax (red[c], 1.0f - g);

            col.inMin  = juce::jmin (col.inMin, d[c]);   col.inMax  = juce::jmax (col.inMax, d[c]);
            col.outMin = juce::jmin (col.outMin, y[c]);  col.outMax = juce::jmax (col.outMax, y[c]);
            if (m > 1.0e-4f) col.reductionDb = juce::jmax (col.reductionDb, 1.0f - g);
        }
        drivePeak = juce::jmax (drivePeak, peak);

        // GLUE: el detector corre a la frecuencia del host; la ganancia se interpola entre muestras.
        if (gl > 0.0f)
        {
            gluePeak = juce::jmax (gluePeak, std::abs (y[0]), std::abs (y[1]));
            glueGain += glueStep;
            for (int c = 0; c < channels; ++c)
            {
                const float v = y[c] / ce, sq = v * v;                       // 2.º armónico muy leve, propio de un VCA
                const float col2 = 0.0015f * ce * (sq - vcaDc[(size_t) c] (sq));
                const float p = juce::jlimit (-ce, ce, y[c] * glueGain + col2);
                y[c] += (p - y[c]) * gl;
            }
        }

        for (int c = 0; c < channels; ++c)
        {
            const float p = y[c] * go;
            io[c][i] = x[c] + (p - x[c]) * mx;
        }

        if (++sub == factor)
        {
            sub = 0;
            if (gl > 0.0f)
            {
                glueDb   = glue.next (gluePeak, ceilingDb);
                glueStep = (gainOf (-glueDb) - glueGain) * invFactor;
                gluePeak = 0;
            }
            else { glue.reset(); glueDb = 0; glueGain = 1; glueStep = 0; }

            if (++colCount >= colLength)
            {
                col.reductionDb = -toDb (1.0f - juce::jmin (col.reductionDb, 0.9999f));
                telemetry.pushColumn (col);
                resetColumn();
            }
        }
    }

    for (int c = 0; c < 2; ++c)
        Telemetry::raise (telemetry.reduction[c], -toDb (1.0f - juce::jmin (red[juce::jmin (c, channels - 1)], 0.9999f)));
    Telemetry::raise (telemetry.drive, drivePeak);
    telemetry.glueDb.store (glueDb * glueOn.getCurrentValue(), std::memory_order_relaxed);
}

void ClipperEngine::processChunk (float* const* io, int n, const Settings& s) noexcept
{
    // Cambiar de filtro (2x..16x, HQ) se hace con un fundido corto: baja, conmuta y sube.
    if (wanted != filter)
    {
        if (gate.getCurrentValue() <= 0.0f) { selectFilter (wanted); muteLeft = getLatencySamples(); }
        else                                gate.setTargetValue (0.0f);
    }
    else if (muteLeft <= 0 && gate.getTargetValue() < 1.0f)
        gate.setTargetValue (1.0f);

    const int lat = getLatencySamples(), start = dryWrite;
    for (int c = 0; c < channels; ++c)
        for (int i = 0; i < n; ++i)
        {
            if (! std::isfinite (io[c][i])) io[c][i] = 0.0f;
            dry.setSample (c, (start + i) & dryMask, io[c][i]);
        }
    dryWrite = (start + n) & dryMask;

    juce::dsp::AudioBlock<float> block (io, (size_t) channels, (size_t) n);
    auto& o = *os[(size_t) filter];
    auto up = o.processSamplesUp (block);
    float* ptr[2] { up.getChannelPointer (0), channels > 1 ? up.getChannelPointer (1) : nullptr };
    processCore (ptr, (int) up.getNumSamples(), (int) o.getOversamplingFactor());
    o.processSamplesDown (block);

    float pk[2] { 0, 0 };
    for (int i = 0; i < n; ++i)
    {
        const float by = bypass.getNextValue(), lim = limitGain.getNextValue();
        float ga = 0.0f;
        if (muteLeft > 0) --muteLeft; else ga = gate.getNextValue();

        float f[2] { io[0][i], channels > 1 ? io[1][i] : 0.0f };
        guard.process (f, channels, lim, s.autoCeiling);

        float power = 0;
        for (int c = 0; c < channels; ++c)
        {
            float y = f[c];
            if (s.dither)
            {
                y = dither.process (y, c, s.ditherBits, s.noiseShape);
                if (s.autoCeiling) y = juce::jlimit (-lim, lim, y);
            }
            const float d = dry.getSample (c, (start + i - lat) & dryMask);
            if      (by >= 1.0f) y = d;                                   // bypass exacto, bit a bit
            else if (by >  0.0f) y += (d - y) * by;
            if (ga < 1.0f) y *= ga;
            io[c][i] = y;
            pk[c] = juce::jmax (pk[c], std::abs (y));
            power += y * y;
        }
        rmsState += (power / (float) channels - rmsState) * rmsK;
    }
    if (rmsState < 1.0e-14f) rmsState = 0;

    for (int c = 0; c < 2; ++c) Telemetry::raise (telemetry.level[c], pk[juce::jmin (c, channels - 1)]);
    telemetry.rms.store (std::sqrt (rmsState), std::memory_order_relaxed);
}
} // namespace rich
