#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "Plugin.h"

class CalibradorEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit CalibradorEditor(CalibradorProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    void chooseFile(const juce::String& title, const juce::String& pattern, bool save,
                    std::function<void(juce::File)>);
    void warn(const juce::String&);

    CalibradorProcessor& proc;
    juce::ComboBox env;
    juce::Slider envAmount, corrAmount, output;
    juce::Label envLabel, envAmountLabel, corrAmountLabel, outputLabel;
    juce::ToggleButton correction { juce::String::fromUTF8("Corrección") }, mono { "Mono" };
    juce::TextButton load { juce::String::fromUTF8("Cargar perfil de audífonos…") }, clear { "Quitar perfil" },
                     savePreset { juce::String::fromUTF8("Guardar preset…") },
                     loadPreset { juce::String::fromUTF8("Abrir preset…") };
    juce::Rectangle<int> graph;
    std::unique_ptr<juce::FileChooser> chooser;

    using APVTS = juce::AudioProcessorValueTreeState;
    std::unique_ptr<APVTS::ComboBoxAttachment> envAtt;
    std::unique_ptr<APVTS::SliderAttachment> envAmountAtt, corrAmountAtt, outputAtt;
    std::unique_ptr<APVTS::ButtonAttachment> correctionAtt, monoAtt;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CalibradorEditor)
};
