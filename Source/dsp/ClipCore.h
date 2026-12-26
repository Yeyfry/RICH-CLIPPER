#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

/*  RICH CLIPPER - matemática pura del clipper (C++ sin dependencias y sin nada de interfaz).

    Todas las curvas dejan intacto lo que queda por debajo de su umbral T y nunca pasan del techo C.
    Soft Knee baja T: cuanto más alto, antes empieza a redondear.

      HARD     recorte recto; la rodilla añade una transición cuadrática corta
      SOFT     tangente hiperbólica, redondeo largo y asintótico
      QUINTIC  polinomio de 5.º grado: llega al techo con pendiente y curvatura cero
      CLIP     comprime 2:1 (en dB) el tramo final y recorta en el techo                      */
namespace rich
{
enum Curve { hard = 0, soft, quintic, clip, numCurves };

struct ClipShape
{
    float C = 1.0f, knee = 0.0f;
    std::array<float, numCurves> T { 1, 1, 1, 1 }, range { 0, 0, 0, 0 }, inv { 0, 0, 0, 0 };

    void set (float ceiling, float softKnee) noexcept          // techo lineal, 0..1
    {
        C = ceiling;  knee = softKnee;
        T[hard]    = C * (1.0f - 0.50f * knee);
        T[soft]    = C * (0.85f - 0.75f * knee);
        T[quintic] = C * (0.95f - 0.85f * knee);
        T[clip]    = C * std::pow (10.0f, -0.6f * knee);       // 0..12 dB bajo el techo
        for (int i = 0; i < numCurves; ++i)
        {
            range[(size_t) i] = C - T[(size_t) i];
            inv[(size_t) i]   = range[(size_t) i] > 1.0e-9f ? 1.0f / range[(size_t) i] : 0.0f;
        }
    }

    /** x >= 0 */
    float magnitude (int curve, float x) const noexcept
    {
        const auto i = (size_t) curve;
        if (x <= T[i]) return x;
        if (inv[i] <= 0.0f) return C;
        const float u = (x - T[i]) * inv[i];
        switch (curve)
        {
            case hard:    return u < 2.0f ? T[i] + range[i] * (u - 0.25f * u * u) : C;
            case soft:    return T[i] + range[i] * std::tanh (u);
            case quintic:
            {
                if (u >= 1.875f) return C;
                const float t = u * (1.0f / 1.875f), t2 = t * t;
                return T[i] + range[i] * t * (15.0f - 10.0f * t2 + 3.0f * t2 * t2) * 0.125f;
            }
            default:      return std::min (std::sqrt (T[i] * x), C);
        }
    }
};

/** SATURATION: color antes del recorte. Armónicos impares suaves + un poco de 2.º. */
struct Saturator
{
    float C = 1.0f, invC = 1.0f, h = 0.0f, even = 0.0f;
    void set (float ceiling, float amount) noexcept
    {
        C = ceiling;  invC = 1.0f / ceiling;  h = 1.5f * amount;  even = 0.06f * amount;
    }
    float odd (float x) const noexcept
    {
        const float v = x * invC;
        return x * std::sqrt ((1.0f + h) / (1.0f + h * v * v));
    }
    float evenPart (float x) const noexcept
    {
        const float v2 = std::min (x * x * invC * invC, 1.0f);
        return C * even * v2 * (1.0f - v2);
    }
};

struct OnePole
{
    float z = 0.0f, k = 0.0f;
    void  setCutoff (double hz, double sr) noexcept { k = (float) (1.0 - std::exp (-2.0 * 3.14159265358979323846 * hz / sr)); }
    float operator() (float x) noexcept             { z += k * (x - z); return z; }
};

inline float toDb (float g) noexcept { return 20.0f * std::log10 (std::max (g, 1.0e-6f)); }

/*  GLUE - compresor de bus tipo VCA inspirado en el SSL serie G:
      detector feed-forward enlazado en estéreo, ratio 4:1 con rodilla suave, ataque de 10 ms y
      release "auto" (una constante rápida y otra lenta en paralelo).
    La reducción pasa por un tope suave: por construcción, nunca llega a pasar de 1 dB.       */
struct GlueComp
{
    static constexpr float maxReductionDb = 1.0f, thresholdBelowCeiling = 10.0f, ratio = 4.0f, kneeDb = 6.0f;

    void prepare (double sr) noexcept
    {
        auto k = [sr] (double sec) { return (float) (1.0 - std::exp (-1.0 / (sec * sr))); };
        attFast = k (0.010);  relFast = k (0.10);
        attSlow = k (0.300);  relSlow = k (1.20);
        reset();
    }
    void reset() noexcept { fast = slow = 0.0f; }

    /** Pico estéreo de una muestra y techo en dB -> reducción en dB (0..1). */
    float next (float peak, float ceilingDb) noexcept
    {
        const float over = toDb (peak) - (ceilingDb - thresholdBelowCeiling);
        float want = 0.0f;
        if (over > kneeDb * 0.5f)       want = over;
        else if (over > -kneeDb * 0.5f) { const float q = over + kneeDb * 0.5f; want = q * q / (2.0f * kneeDb); }
        want *= 1.0f - 1.0f / ratio;
        want  = maxReductionDb * (1.0f - std::exp (-want / maxReductionDb));

        fast += (want - fast) * (want > fast ? attFast : relFast);
        slow += (want - slow) * (want > slow ? attSlow : relSlow);
        return std::max (fast, slow);
    }
    float fast = 0, slow = 0, attFast = 0, relFast = 0, attSlow = 0, relSlow = 0;
};

/** Curva estática que dibuja la pantalla: la misma cuenta que usa el audio. x >= 0 */
inline float displayTransfer (float x, const ClipShape& c, const Saturator& s, int curve, float wet) noexcept
{
    return x + (c.magnitude (curve, s.odd (x)) - x) * wet;
}
} // namespace rich
