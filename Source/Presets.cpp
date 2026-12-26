#include "Presets.h"

namespace rich
{
const std::vector<FactoryPreset>& factoryPresets()
{
    // nombre, input, ceiling, knee %, curva, saturation %, output, oversampling (0..3 = 2x..16x), wet %, link %, dither, glue
    auto make = [] (float in, float ce, float kn, int cu, float sa, float out, int os, float wet = 100, float link = 100, bool dither = false, bool glue = false)
    {
        Settings s;
        s.inputDb = in;  s.ceilingDb = ce;  s.knee = kn;  s.curve = cu;  s.saturation = sa;  s.outputDb = out;
        s.oversampling = os;  s.wet = wet;  s.link = link;  s.dither = dither;  s.glue = glue;
        return s;
    };
    static const std::vector<FactoryPreset> list {
        { "Init",                          make (0,    -0.2f,  0, hard,    0,   0,    1) },
        { "Master Hard Clip - Rich Punch", make (3.5f, -0.2f, 24, hard,    50, -0.5f, 1, 100, 100, true) },
        { "Master Clean Loud",             make (2.5f, -0.3f, 10, quintic, 10,  0,    2) },
        { "Master Glue",                   make (3.0f, -0.3f, 20, quintic, 15,  0,    2, 100, 100, false, true) },
        { "Mix Bus Safety",                make (0,    -1.0f,  0, hard,    0,   0,    2) },
        { "Drum Bus Smack",                make (5.0f, -0.5f, 30, clip,    30, -1.0f, 1, 100, 50) },
        { "Kick Hard Edge",                make (4.0f, -0.3f,  0, hard,    25, -0.5f, 1, 100, 0) },
        { "Snare Crack",                   make (6.0f, -1.0f, 15, hard,    40, -1.5f, 1, 100, 0) },
        { "808 Fat Clip",                  make (6.0f, -1.0f, 55, soft,    60, -2.0f, 2) },
        { "Vocal Peak Tamer",              make (1.0f, -3.0f, 45, quintic, 10,  0,    2) },
        { "Parallel Crush",                make (12.0f,-3.0f, 40, soft,    70,  0,    2, 35) },
    };
    return list;
}

juce::File UserPresets::folder()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("RICH CLIPPER").getChildFile ("Presets");
}

juce::Array<juce::File> UserPresets::list()
{
    auto files = folder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + extension);
    files.sort();
    return files;
}
} // namespace rich
