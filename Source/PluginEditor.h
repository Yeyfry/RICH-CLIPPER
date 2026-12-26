#pragma once
#include "PluginProcessor.h"
#include "gui/ScreenView.h"

class RichClipperEditor final : public juce::AudioProcessorEditor
{
public:
    explicit RichClipperEditor (RichClipperProcessor&);
    ~RichClipperEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1c0410)); }
    void resized() override;
    void advance (float seconds);                        // un cuadro de animación (las pruebas lo llaman directo)

private:
    struct Backdrop final : rich::RackItem
    {
        explicit Backdrop (rich::Shared&);
        void paint (juce::Graphics&) override;
        void tick (float) override;
        int lastMode = -1;
    };
    struct Look final : juce::LookAndFeel_V4
    {
        Look();
        void drawCornerResizer (juce::Graphics&, int, int, bool, bool) override {}
    };
    template <typename T, typename... Args> T& add (Args&&... args)
    {
        auto p = std::make_unique<T> (shared, std::forward<Args> (args)...);
        auto& r = *p;
        panel.addAndMakeVisible (r);
        items.push_back (std::move (p));
        return r;
    }
    rich::Button& button (juce::Rectangle<float>, std::function<juce::String()>, std::function<bool()>, std::function<void()>,
                          const juce::String& tip, float px = 13.0f, rich::Button::Icon = rich::Button::noIcon);
    void buildHeader();  void buildLeft();  void buildRight();
    void savePreset();   void openPreset();  void mainMenu();  void settingsMenu();

    RichClipperProcessor& proc;
    rich::Skin skin;
    rich::Shared shared { proc, skin };
    Look look;
    juce::Component panel;
    std::vector<std::unique_ptr<rich::RackItem>> items;
    juce::Component *menuButton = nullptr, *gearButton = nullptr;
    juce::TooltipWindow tips { this, 700 };
    std::unique_ptr<juce::FileChooser> chooser;
    double lastTime = 0.0;
    juce::VBlankAttachment vblank;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RichClipperEditor)
};
