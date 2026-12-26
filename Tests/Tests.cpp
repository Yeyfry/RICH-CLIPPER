/*  Pruebas de RICH CLIPPER. Uso:  RichClipperTests [carpeta_para_capturas]  */
#include "PluginEditor.h"
#include <iostream>

using namespace juce;
namespace
{
int failures = 0;
void check (bool ok, const String& what, const String& detail = {})
{
    std::cout << (ok ? "  ok    " : "  FAIL  ") << what << (detail.isNotEmpty() ? "  [" + detail + "]" : String()) << std::endl;
    if (! ok) ++failures;
}

constexpr double SR = 48000.0;
using Buf = AudioBuffer<float>;
using rich::Settings;
double dB (double a) { return 20.0 * std::log10 (jmax (a, 1.0e-12)); }
float lin (double d) { return (float) std::pow (10.0, d / 20.0); }

Buf sine (double hz, float amp, int n, double sr = SR)
{
    Buf b (2, n);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, amp * (float) std::sin (MathConstants<double>::twoPi * hz * i / sr));
    return b;
}
Buf noise (float amp, int n)
{
    Buf b (2, n); Random r (42);
    for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, amp * (r.nextFloat() * 2 - 1));
    return b;
}
/** Bucle con pegada: bombo, caja, hats y bajo. */
Buf beat (float amp, int n, double sr = SR)
{
    Buf b (2, n); Random r (7);
    const double q = 60.0 / 124.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / sr, k = std::fmod (t, q), s = std::fmod (t + q, 2 * q), h = std::fmod (t + q * 0.5, q);
        double v = 0.95 * std::sin (6.2832 * (46 * k + 7.2 * (1 - std::exp (-k * 34)))) * std::exp (-k * 8);
        v += 0.18 * std::sin (6.2832 * 87.3 * t) + 0.08 * std::sin (6.2832 * 349 * t);
        const double nz = r.nextDouble() * 2 - 1;
        v += 0.55 * nz * std::exp (-s * 26) + 0.22 * nz * std::exp (-h * 60);
        b.setSample (0, i, amp * (float) v);  b.setSample (1, i, amp * (float) (v * 0.93 + 0.03 * nz));
    }
    return b;
}
int run (rich::ClipperEngine& e, Buf& b, const Settings& s, int block)
{
    for (int p = 0; p < b.getNumSamples(); p += block)
    {
        float* ch[2] { b.getWritePointer (0) + p, b.getWritePointer (b.getNumChannels() - 1) + p };
        Buf v (ch, b.getNumChannels(), jmin (block, b.getNumSamples() - p)); e.process (v, s);
    }
    return e.getLatencySamples();
}
int process (Buf& b, const Settings& s, int block = 256) { auto e = std::make_unique<rich::ClipperEngine>(); e->prepare (SR, block, b.getNumChannels(), s); return run (*e, b, s, block); }
double tone (const Buf& b, double hz, int from, int n)
{
    double re = 0, im = 0, w = 0;
    for (int i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (MathConstants<double>::twoPi * i / n), a = MathConstants<double>::twoPi * hz * i / SR, x = b.getSample (0, from + i) * win;
        re += x * std::cos (a); im -= x * std::sin (a); w += win;
    }
    return 2.0 * std::sqrt (re * re + im * im) / w;
}
/** Pico real medido aparte: interpolación sinc de 8x y 64 muestras. */
double truePeak (const Buf& b, int from, int to)
{
    double pk = 0;
    for (int i = from + 32; i < to - 32; ++i)
    {
        if (jmax (std::abs (b.getSample (0, i)), std::abs (b.getSample (0, i + 1))) < 0.35f * b.getMagnitude (from, to - from)) continue;
        for (int p = 0; p < 8; ++p)
        {
            double v = 0;
            for (int k = -31; k <= 32; ++k)
            {
                const double t = p / 8.0 - k, w = 0.5 + 0.5 * std::cos (MathConstants<double>::pi * t / 32.5);
                v += b.getSample (0, i + k) * (std::abs (t) < 1e-9 ? 1.0 : std::sin (MathConstants<double>::pi * t) / (MathConstants<double>::pi * t)) * w;
            }
            pk = jmax (pk, std::abs (v));
        }
    }
    return pk;
}
float maxStep (const Buf& b, int from, int to) { float m = 0; for (int i = from + 1; i < to; ++i) m = jmax (m, std::abs (b.getSample (0, i) - b.getSample (0, i - 1))); return m; }

void testDsp()
{
    std::cout << "\nCurvas" << std::endl;
    const char* names[] { "HARD", "SOFT", "QUINTIC", "CLIP" };
    for (int k = 0; k < 4; ++k)
    {
        bool mono = true, bound = true, below = true, cont = true;
        for (float ce : { 1.0f, 0.5f, 0.13f }) for (float kn = 0; kn <= 1.001f; kn += 0.1f)
        {
            rich::ClipShape s; s.set (ce, jmin (kn, 1.0f)); float last = 0;
            for (float x = 0; x < 6 * ce; x += 0.001f * ce)
            {
                const float y = s.magnitude (k, x);
                mono &= y >= last - 1e-5f; bound &= y <= ce * 1.000001f; cont &= y - last < 0.0021f * ce;
                if (x <= s.T[(size_t) k]) below &= exactlyEqual (y, x);
                last = y;
            }
        }
        check (mono && bound && below && cont, String (names[k]) + ": continua, creciente, exacta bajo el umbral y nunca pasa del techo");
    }

    std::cout << "\nMotor" << std::endl;
    Settings plain; plain.ceilingDb = 0; plain.oversampling = 1;
    for (int hq : { 1, 0 }) for (int os = 0; os < 4; ++os)
    {
        auto s = plain; s.hq = hq; s.oversampling = os;
        auto in = sine (997, 0.8f, 20000), out = in; const int lat = process (out, s);
        double e = 0; for (int i = 4000; i < 19000; ++i) e = jmax (e, (double) std::abs (out.getSample (0, i) - in.getSample (0, i - lat)));
        check (dB (e) < -46, String ("Transparente por debajo del techo, ") + String (2 << os) + "x " + (hq ? "HQ" : "low latency"), "latencia " + String (lat) + ", error " + String (dB (e), 1) + " dB");
    }
    for (int os = 0; os < 4; ++os)
    {
        Settings s; s.inputDb = 12; s.ceilingDb = -1; s.oversampling = os; s.curve = os; s.knee = 20; s.saturation = 40; s.link = 0;
        auto b = noise (1.0f, 24000); process (b, s);
        check (b.getMagnitude (0, 24000) <= lin (-1) + 1e-5f, "Auto Ceiling: pico de muestra bajo -1 dB a " + String (2 << os) + "x", String (dB (b.getMagnitude (0, 24000)), 3) + " dB");
    }
    {
        double tp[2];
        for (int on : { 0, 1 }) { Settings s; s.inputDb = 8; s.ceilingDb = -1; s.autoCeiling = on; auto b = beat (0.9f, 48000); process (b, s); tp[on] = dB (truePeak (b, 6000, 46000)); }
        check (tp[1] < -0.85 && tp[0] > tp[1], "Auto Ceiling contiene los picos entre muestras", "apagado " + String (tp[0], 2) + " dBTP, encendido " + String (tp[1], 2) + " dBTP con techo en -1");
    }
    {
        Settings s; s.inputDb = 12; s.ceilingDb = -6; s.outputDb = 4; auto a = sine (200, 0.9f, 20000), b = a; process (a, s); s.ceilingLink = false; process (b, s);
        const double pa = dB (a.getMagnitude (8000, 10000)), pb = dB (b.getMagnitude (8000, 10000));
        check (std::abs (pa + 2) < 0.15 && pb <= -5.99, "Ceiling Link: el limite sigue a Output; sin el, queda fijo", String (pa, 2) + " / " + String (pb, 2) + " dB");
    }
    {   // aliasing: 7 kHz duro -> 7.º armónico (49 kHz) se refleja en 1 kHz
        double al[4]; String txt;
        for (int os = 0; os < 4; ++os) { Settings s; s.inputDb = 12; s.oversampling = os; auto b = sine (7000, 0.9f, 48000); process (b, s); al[os] = dB (tone (b, 1000, 9600, 32000)); txt << String (al[os], 1) << (os < 3 ? " / " : " dB a 2x/4x/8x/16x"); }
        check (al[1] < -60 && al[3] < -60, "Aliasing bajo", txt);
    }
    {   // más nivel promedio con el mismo pico
        Settings s; s.inputDb = 4; s.ceilingDb = 0; auto in = beat (0.95f, 96000); in.applyGain (0.999f / in.getMagnitude (0, 96000)); auto out = in; process (out, s);
        check (dB (out.getRMSLevel (0, 9600, 80000)) - dB (in.getRMSLevel (0, 9600, 80000)) > 3.0 && out.getMagnitude (0, 96000) <= 1.0f, "Gana volumen promedio sin pasar de 0 dBFS",
               "+" + String (dB (out.getRMSLevel (0, 9600, 80000)) - dB (in.getRMSLevel (0, 9600, 80000)), 2) + " dB RMS con +4 dB de Input");
    }
    {   // Wet/Dry en seco
        Settings s; s.inputDb = 12; s.saturation = 80; s.wet = 0; s.ceilingDb = 0; auto in = sine (440, 0.7f, 20000), out = in; const int lat = process (out, s);
        double e = 0; for (int i = 4000; i < 19000; ++i) e = jmax (e, (double) std::abs (out.getSample (0, i) - in.getSample (0, i - lat)));
        check (dB (e) < -54, "Wet 0 % = entrada original", String (dB (e), 1) + " dB");
    }
    {   // enlace estéreo
        Settings s; s.inputDb = 0; s.ceilingDb = -6; auto b = sine (300, 1.0f, 12000); b.applyGain (1, 0, 12000, 0.4f); auto d = b; process (b, s); s.link = 0; process (d, s);
        const double r1 = dB (b.getRMSLevel (0, 6000, 4800)) - dB (b.getRMSLevel (1, 6000, 4800)), r2 = dB (d.getRMSLevel (0, 6000, 4800)) - dB (d.getRMSLevel (1, 6000, 4800));
        check (std::abs (r1 - dB (1 / 0.4)) < 0.1 && r2 < r1 - 2, "Stereo Link 100 % conserva la imagen", String (r1, 2) + " dB enlazado, " + String (r2, 2) + " dB en dual mono");
    }

    std::cout << "\nGlue (modo B)" << std::endl;
    {
        Settings s; s.inputDb = 5; s.ceilingDb = -0.3f; s.modeB = true; s.glue = true;
        double worst = 0, sum = 0; int n = 0;
        for (float drive : { 1.0f, 4.0f })
        {
            auto e = std::make_unique<rich::ClipperEngine>(); e->prepare (SR, 64, 2, s); auto b = beat (0.9f * drive, 240000);
            for (int p = 0; p < 240000; p += 64) { float* ch[2] { b.getWritePointer (0) + p, b.getWritePointer (1) + p }; Buf v (ch, 2, 64); e->process (v, s);
                const double g = e->telemetry.glueDb.load(); worst = jmax (worst, g); if (drive < 2 && p > 48000) { sum += g; ++n; } }
            check (b.getMagnitude (0, 240000) <= lin (-0.3) + 1e-5f, "Techo intacto con Glue");
        }
        check (worst <= 1.0 && sum / n > 0.3, "Comprime siempre menos de 1 dB", "maximo " + String (worst, 3) + " dB, promedio " + String (sum / n, 2) + " dB");

        auto off = beat (0.9f, 96000), on = off, modeA = off; auto t = s; t.glue = false; process (off, t); process (on, s); t = s; t.modeB = false; process (modeA, t);
        double same = 0; for (int i = 0; i < 96000; ++i) same = jmax (same, (double) std::abs (modeA.getSample (0, i) - off.getSample (0, i)));
        check (same < 1e-7, "En el modo A el Glue no actua");
        double maxDrop = 0; for (int p = 9600; p < 90000; p += 480) maxDrop = jmax (maxDrop, dB (off.getRMSLevel (0, p, 480)) - dB (on.getRMSLevel (0, p, 480)));
        check (maxDrop > 0.3 && maxDrop < 1.1, "Caida real medida en el audio", String (maxDrop, 2) + " dB");
    }

    std::cout << "\nSalida" << std::endl;
    for (int bits : { 16, 24 }) for (int sh = 0; sh < 3; ++sh)
    {
        Settings s; s.dither = true; s.ditherBits = bits; s.noiseShape = sh; auto b = sine (1000, 0.25f, 24000); process (b, s);
        const double q = std::pow (2.0, bits - 1); double off = 0; for (int i = 1000; i < 24000; ++i) { const double v = b.getSample (0, i) * q; off = jmax (off, std::abs (v - std::round (v))); }
        check (off < (bits == 16 ? 0.002 : 0.26), "Dither a " + String (bits) + " bits, forma " + String (sh), "fuera de rejilla " + String (off, 4) + " LSB");
    }
    for (int os : { 0, 3 })
    {
        Settings s; s.bypass = true; s.oversampling = os; s.inputDb = 9; s.dither = true; auto in = noise (0.9f, 9000), out = in; const int lat = process (out, s, 100);
        bool same = true; for (int i = 1000; i < 9000; ++i) same &= exactlyEqual (out.getSample (1, i), in.getSample (1, i - lat));
        check (same, "Bypass identico bit a bit a " + String (2 << os) + "x");
    }
    {
        auto e = std::make_unique<rich::ClipperEngine>(); Settings s; s.inputDb = 3; s.ceilingDb = -3; s.modeB = true; e->prepare (SR, 128, 2, s);
        auto b = sine (110, 0.6f, 192000); const float natural = maxStep (b, 0, 192000) * lin (3);
        for (int p = 0, n = 0; p < 192000; p += 128, ++n)
        {
            if (n % 60 == 10) s.curve = (s.curve + 1) % 4;
            if (n % 60 == 20) s.glue = ! s.glue;
            if (n % 60 == 30) s.bypass = ! s.bypass;
            if (n % 60 == 40) s.knee = s.knee > 50 ? 0.0f : 100.0f;
            if (n % 120 == 50) s.oversampling = (s.oversampling + 1) % 4;
            if (n % 240 == 55) s.hq = ! s.hq;
            if (n % 120 == 115) s.saturation = s.saturation > 50 ? 0.0f : 100.0f;
            float* ch[2] { b.getWritePointer (0) + p, b.getWritePointer (1) + p }; Buf v (ch, 2, 128); e->process (v, s);
        }
        check (maxStep (b, 0, 192000) < natural * 2.5f, "Cambiar curva, Glue, Bypass, Knee, Saturation, oversampling y HQ sin clics", "salto max " + String (maxStep (b, 0, 192000), 4) + " (natural " + String (natural, 4) + ")");
    }
    {
        Settings s; s.oversampling = 3; s.modeB = s.glue = true; s.saturation = 50; auto e = std::make_unique<rich::ClipperEngine>(); e->prepare (SR, 64, 2, s); Buf b (2, 512); bool ok = true;
        for (int k = 0; k < 60; ++k) { b.clear(); if (k == 3) for (int i = 0; i < 512; ++i) b.setSample (0, i, std::numeric_limits<float>::quiet_NaN()); if (k == 6) b.setSample (1, 5, 1e20f); e->process (b, s);
            for (int i = 0; i < 512; ++i) ok &= std::isfinite (b.getSample (0, i)) && std::isfinite (b.getSample (1, i)); }
        check (ok && b.getMagnitude (0, 512) < 1e-5f, "Aguanta NaN, picos absurdos y bloques mayores de lo anunciado", String (b.getMagnitude (0, 512), 9));
        String cpu; double worst = 0;
        for (int os = 0; os < 4; ++os) { s.oversampling = os; s.knee = 40; s.curve = os; auto big = beat (0.9f, 480000); const auto t0 = Time::getMillisecondCounterHiRes(); process (big, s, 512); const double c = (Time::getMillisecondCounterHiRes() - t0) / 100.0; worst = jmax (worst, c); cpu << String (c, 1) << (os < 3 ? " / " : " % a 2x/4x/8x/16x"); }
        check (worst < 60, "CPU con todo encendido, estereo 48 kHz", cpu);
    }
}

void testPlugin()
{
    std::cout << "\nPlugin" << std::endl;
    RichClipperProcessor p; p.setPlayConfigDetails (2, 2, SR, 512); p.prepareToPlay (SR, 512);
    check (p.getLatencySamples() > 0 && p.getLatencySamples() == p.engine.getLatencySamples(), "Informa su latencia al host", String (p.getLatencySamples()) + " muestras a 4x HQ");
    p.applyFactoryPreset (3);
    check (p.value (rich::id::glue) > 0.5f && p.value (rich::id::mode) > 0.5f, "El preset Master Glue abre el modo B");
    p.applyFactoryPreset (1); const auto name = p.presetName; MemoryBlock st; p.getStateInformation (st);
    RichClipperProcessor q; q.setStateInformation (st.getData(), (int) st.getSize());
    check (q.presetName == name && std::abs (q.value (rich::id::input) - 3.5f) < 0.01f && q.value (rich::id::dither) > 0.5f, "Guarda y recupera el estado", name);
    p.undo(); check (p.presetName == "Master Glue", "Undo"); p.redo(); check (p.presetName == name, "Redo");
    p.stepPreset (1); check (p.presetName == "Master Clean Loud", "Flechas de preset"); p.stepPreset (-1);
    auto f = File::createTempFile (".richpreset"); p.setFromGui (rich::id::knee, 61); const bool saved = p.saveUserPreset (f); p.setFromGui (rich::id::knee, 0);
    check (saved && p.loadUserPreset (f) && std::abs (p.value (rich::id::knee) - 61) < 0.1f, "Presets de usuario"); f.deleteFile();
}

void shots (const File& dir)
{
    dir.createDirectory();
    RichClipperProcessor p; p.setPlayConfigDetails (2, 2, 48000, 512); p.prepareToPlay (48000, 512); p.uiScale = 1.0f;
    auto shot = [&] (const String& name, float amp)
    {
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto* e = dynamic_cast<RichClipperEditor*> (ed.get());
        auto all = beat (amp, 512 * 413, 48000);
        for (int i = 0; i < 413; ++i) { Buf v (2, 512); for (int c = 0; c < 2; ++c) v.copyFrom (c, 0, all, c, i * 512, 512); MidiBuffer m; p.processBlock (v, m); e->advance (512.0f / 48000.0f); }
        auto im = e->createComponentSnapshot (e->getLocalBounds(), true, 1.0f);
        auto file = dir.getChildFile (name); file.deleteFile(); FileOutputStream o (file); PNGImageFormat().writeImageToStream (im, o);
        std::cout << "  " << file.getFullPathName() << std::endl;
    };
    p.applyFactoryPreset (1); shot ("modo-A.png", 0.62f);
    p.setFromGui (rich::id::mode, 1); p.setFromGui (rich::id::glue, 1); p.setFromGui (rich::id::curve, 2); shot ("modo-B.png", 0.62f);
    p.applyFactoryPreset (0); p.setFromGui (rich::id::mode, 0); p.setFromGui (rich::id::ceiling, -4); p.setFromGui (rich::id::curve, 1); p.setFromGui (rich::id::knee, 60); shot ("modo-A-reposo.png", 0.25f);
}
} // namespace

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    testDsp(); testPlugin();
    if (argc > 1) shots (File::getCurrentWorkingDirectory().getChildFile (String (argv[1])));
    std::cout << (failures == 0 ? "\nTODO CORRECTO" : "\nFALLOS: " + String (failures)) << std::endl;
    return failures == 0 ? 0 : 1;
}
