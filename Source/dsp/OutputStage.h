#pragma once
#include "ClipCore.h"
#include <vector>

namespace rich
{
/*  AUTO CEILING - seguridad final. Mide el pico entre muestras (interpolación 8x) y, con una
    anticipación corta, baja la ganancia lo justo para no pasar del límite.
    Si nada lo supera, la señal sale idéntica, solo retrasada.                                  */
class TruePeakGuard
{
public:
    static constexpr int look = 32, taps = 32, phases = 8, firDelay = taps / 2, latency = look + firDelay;

    void prepare (double sr)
    {
        release = (float) (1.0 - std::exp (-1.0 / (0.030 * sr)));
        for (int p = 1; p < phases; ++p)
        {
            double sum = 0;
            for (int n = 0; n < taps; ++n)
            {
                const double t = (double) n - (taps / 2 - 1) - (double) p / phases, w = t / (taps / 2.0);
                const double win = std::abs (w) < 1.0 ? 0.54 + 0.46 * std::cos (pi * w) : 0.0;
                const double s = std::abs (t) < 1e-9 ? 1.0 : std::sin (pi * t) / (pi * t);
                fir[p - 1][n] = (float) (s * win);  sum += s * win;
            }
            for (auto& c : fir[p - 1]) c = (float) (c / sum);
        }
        reset();
    }
    void reset()
    {
        for (auto& d : delay) d.fill (0.0f);
        need.fill (1.0f);  box.fill (1.0f);  boxSum = (double) box.size();  held = 1.0f;  pos = 0;
    }

    /** Procesa una trama en su sitio. Con active == false solo retrasa. */
    void process (float* frame, int channels, float limit, bool active) noexcept
    {
        constexpr int mask = size - 1;
        for (int c = 0; c < channels; ++c) delay[(size_t) c][(size_t) (pos & mask)] = frame[c];

        // Pico (muestra e intermuestra) alrededor de la posición pos - firDelay
        float g = 1.0f;
        if (active)
        {
            float peak = 0.0f;
            for (int c = 0; c < channels; ++c)
            {
                const auto& d = delay[(size_t) c];
                const float s0 = std::abs (d[(size_t) ((pos - firDelay) & mask)]), s1 = std::abs (d[(size_t) ((pos - firDelay + 1) & mask)]);
                peak = std::max (peak, s0);
                if (std::max (s0, s1) < 0.4f * limit) continue;            // lejos del límite: no hace falta interpolar
                for (const auto& f : fir)
                {
                    float v = 0.0f;
                    for (int n = 0; n < taps; ++n) v += f[(size_t) n] * d[(size_t) ((pos - taps + 1 + n) & mask)];
                    peak = std::max (peak, std::abs (v));
                }
            }
            if (peak > limit) g = limit / peak;
        }

        need[(size_t) (pos % window)] = g;
        float low = 1.0f;
        for (float n : need) low = std::min (low, n);
        held = std::min (low, held + (1.0f - held) * release);
        if (held > 0.999999f) held = 1.0f;

        auto& slot = box[(size_t) (pos % window)];
        boxSum += (double) held - (double) slot;
        slot = held;
        if (++sinceSync >= 4096) { sinceSync = 0; boxSum = 0; for (float b : box) boxSum += b; }
        float gain = (float) (boxSum / window);
        if (gain > 0.999999f) gain = 1.0f;

        for (int c = 0; c < channels; ++c)
        {
            float y = delay[(size_t) c][(size_t) ((pos - latency) & mask)] * gain;
            if (active) y = std::clamp (y, -limit, limit);
            frame[c] = y;
        }
        ++pos;  if (pos == window * size) pos = 0;
    }

private:
    static constexpr double pi = 3.14159265358979323846;
    static constexpr int size = 128, window = look + 1;
    std::array<std::array<float, size>, 2> delay {};
    std::array<std::array<float, taps>, phases - 1> fir {};
    std::array<float, window> need {}, box {};
    double boxSum = window;
    float held = 1.0f, release = 0.0f;
    int pos = 0, sinceSync = 0;
};

/** DITHER: cuantiza a 16 o 24 bits con ruido TPDF y, si se pide, lo desplaza a los agudos. */
class Dither
{
public:
    void reset() noexcept { for (auto& c : err) c.fill (0.0f); }
    float process (float x, int channel, int bits, int shape) noexcept
    {
        const double q = (double) (1 << (bits - 1));
        auto& e = err[(size_t) channel];
        double fb = 0;
        if (shape == 1)      fb = 0.9 * e[0];
        else if (shape == 2) fb = 1.60 * e[0] - 0.90 * e[1] + 0.20 * e[2];
        const double v = (double) x * q - fb;
        const double y = std::floor (v + rnd() + rnd() + 0.5);
        e[2] = e[1];  e[1] = e[0];  e[0] = (float) (y - v);
        return (float) (y / q);
    }
private:
    double rnd() noexcept      // -0.5 .. 0.5
    {
        seed ^= seed << 13;  seed ^= seed >> 17;  seed ^= seed << 5;
        return (double) seed / 4294967296.0 - 0.5;
    }
    std::array<std::array<float, 3>, 2> err {};
    std::uint32_t seed = 0x9E3779B9u;
};
} // namespace rich
