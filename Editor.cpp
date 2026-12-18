#include "Editor.h"

static juce::String u8s(const char* s) { return juce::String::fromUTF8(s); }

CalibradorEditor::CalibradorEditor(CalibradorProcessor& p) : AudioProcessorEditor(p), proc(p) {
    for (int i = 0; i < (int) hc::environments().size(); ++i)
        env.addItem(u8s(hc::environments()[(size_t) i].name), i + 1);

    auto label = [this](juce::Label& l, const char* text) {
        l.setText(u8s(text), juce::dontSendNotification); addAndMakeVisible(l);
    };
    label(envLabel, "Ambiente");
    label(envAmountLabel, "Intensidad del ambiente (%)");
    label(corrAmountLabel, "Intensidad de corrección (%)");
    label(outputLabel, "Salida (dB)");
    for (auto* s : { &envAmount, &corrAmount, &output }) {
        s->setSliderStyle(juce::Slider::LinearHorizontal);
        s->setTextBoxStyle(juce::Slider::TextBoxRight, false, 60, 22);
        addAndMakeVisible(*s);
    }
    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &env, &correction, &mono, &load, &clear, &savePreset, &loadPreset })
        addAndMakeVisible(*c);

    auto& a = proc.params;
    envAtt        = std::make_unique<APVTS::ComboBoxAttachment>(a, "env", env);
    envAmountAtt  = std::make_unique<APVTS::SliderAttachment>(a, "envAmount", envAmount);
    corrAmountAtt = std::make_unique<APVTS::SliderAttachment>(a, "corrAmount", corrAmount);
    outputAtt     = std::make_unique<APVTS::SliderAttachment>(a, "output", output);
    correctionAtt = std::make_unique<APVTS::ButtonAttachment>(a, "correction", correction);
    monoAtt       = std::make_unique<APVTS::ButtonAttachment>(a, "mono", mono);

    load.onClick = [this] {
        chooseFile("Perfil ParametricEQ (AutoEq)", "*.txt", false, [this](juce::File f) {
            if (f.getSize() > 100000 || !proc.loadProfileText(f.loadFileAsString(), f.getFileNameWithoutExtension()))
                warn(u8s("El archivo no contiene filtros en formato ParametricEQ."));
        });
    };
    clear.onClick = [this] { proc.clearProfile(); };
    savePreset.onClick = [this] {
        chooseFile("Guardar preset", "*.calpreset", true, [this](juce::File f) {
            if (!proc.createPreset()->writeTo(f.withFileExtension("calpreset")))
                warn("No se pudo guardar el preset.");
        });
    };
    loadPreset.onClick = [this] {
        chooseFile("Abrir preset", "*.calpreset", false, [this](juce::File f) {
            auto xml = juce::parseXML(f);
            if (xml == nullptr || !proc.applyPreset(*xml)) warn(u8s("No es un preset válido."));
        });
    };

    setSize(560, 520);
    startTimerHz(10);
}

void CalibradorEditor::chooseFile(const juce::String& title, const juce::String& pattern, bool save,
                                  std::function<void(juce::File)> done) {
    chooser = std::make_unique<juce::FileChooser>(title, juce::File(), pattern);
    const int mode = juce::FileBrowserComponent::canSelectFiles
                    | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                            : juce::FileBrowserComponent::openMode);
    chooser->launchAsync(mode, [done = std::move(done)](const juce::FileChooser& fc) {
        const auto f = fc.getResult();
        if (f != juce::File()) done(f);
    });
}

void CalibradorEditor::warn(const juce::String& message) {
    juce::AlertWindow::showMessageBoxAsync(juce::MessageBoxIconType::WarningIcon, "Calibrador", message);
}

void CalibradorEditor::paint(juce::Graphics& g) {
    g.fillAll(juce::Colour(0xff15171c));
    g.setColour(juce::Colours::white);
    g.setFont(juce::FontOptions(22.0f, juce::Font::bold));
    g.drawText("Calibrador", 20, 12, 200, 28, juce::Justification::centredLeft);

    const auto name = proc.getProfileName();
    g.setFont(juce::FontOptions(13.0f));
    g.setColour(juce::Colours::lightgrey);
    g.drawText(name.isEmpty() ? u8s("Sin perfil de audífonos") : name,
               180, 14, getWidth() - 200, 24, juce::Justification::centredRight);

    // Curva de corrección, +-15 dB, 20 Hz - 20 kHz
    g.setColour(juce::Colour(0xff0c0d10));
    g.fillRect(graph);
    const auto area = graph.toFloat();
    auto yFor = [&](double db) { return area.getCentreY() - (float) (db / 15.0) * area.getHeight() * 0.5f; };
    auto xFor = [&](double f) { return area.getX() + (float) (std::log10(f / 20.0) / 3.0) * area.getWidth(); };
    g.setColour(juce::Colour(0xff2b2e36));
    for (int db : { -10, -5, 0, 5, 10 }) g.drawHorizontalLine((int) yFor(db), area.getX(), area.getRight());
    for (int f : { 100, 1000, 10000 }) g.drawVerticalLine((int) xFor(f), area.getY(), area.getBottom());
    g.setColour(juce::Colours::grey);
    g.setFont(juce::FontOptions(11.0f));
    g.drawText("100", (int) xFor(100) + 3, graph.getBottom() - 16, 40, 14, juce::Justification::left);
    g.drawText("1k", (int) xFor(1000) + 3, graph.getBottom() - 16, 40, 14, juce::Justification::left);
    g.drawText("10k", (int) xFor(10000) + 3, graph.getBottom() - 16, 40, 14, juce::Justification::left);
    g.drawText("+10 dB", graph.getX() + 4, (int) yFor(10) - 14, 50, 14, juce::Justification::left);

    const auto profile = proc.getProfile();
    const float amount = proc.params.getRawParameterValue("corrAmount")->load() / 100.0f;
    const bool on = proc.params.getRawParameterValue("correction")->load() > 0.5f;
    std::vector<hc::Biquad> bq((size_t) profile.count);
    for (int i = 0; i < profile.count; ++i) bq[(size_t) i].set(profile.filters[(size_t) i], 48000, amount);
    juce::Path path;
    for (int x = 0; x <= graph.getWidth(); x += 2) {
        const double f = 20.0 * std::pow(1000.0, (double) x / graph.getWidth());
        double db = profile.preampDb * amount;
        for (auto& b : bq) db += b.magnitudeDb(f, 48000);
        const float px = area.getX() + (float) x, py = yFor(juce::jlimit(-15.0, 15.0, db));
        if (x == 0) path.startNewSubPath(px, py); else path.lineTo(px, py);
    }
    g.setColour(on && profile.count > 0 ? juce::Colour(0xff4fd1c5) : juce::Colours::grey);
    g.strokePath(path, juce::PathStrokeType(2.0f));
}

void CalibradorEditor::resized() {
    auto r = getLocalBounds().reduced(20);
    r.removeFromTop(34);
    graph = r.removeFromTop(160);
    r.removeFromTop(12);
    auto row = r.removeFromTop(30);
    load.setBounds(row.removeFromLeft(250)); row.removeFromLeft(10);
    clear.setBounds(row.removeFromLeft(120)); row.removeFromLeft(20);
    correction.setBounds(row);
    r.removeFromTop(12);
    auto line = [&r](juce::Label& l, juce::Component& c) {
        auto x = r.removeFromTop(30);
        l.setBounds(x.removeFromLeft(210));
        c.setBounds(x);
        r.removeFromTop(6);
    };
    line(corrAmountLabel, corrAmount);
    line(envLabel, env);
    line(envAmountLabel, envAmount);
    line(outputLabel, output);
    mono.setBounds(r.removeFromTop(28));
    auto bottom = r.removeFromBottom(30);
    savePreset.setBounds(bottom.removeFromLeft(bottom.getWidth() / 2 - 5));
    bottom.removeFromLeft(10);
    loadPreset.setBounds(bottom);
}
