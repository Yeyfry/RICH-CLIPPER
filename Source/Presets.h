#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ClipperEngine.h"

namespace rich
{
struct FactoryPreset { const char* name; Settings s; };
const std::vector<FactoryPreset>& factoryPresets();

/** Presets de usuario: un XML por archivo en la carpeta de datos de la aplicación. */
namespace UserPresets
{
    inline constexpr const char* extension = ".richpreset";
    juce::File        folder();
    juce::Array<juce::File> list();
}
} // namespace rich
