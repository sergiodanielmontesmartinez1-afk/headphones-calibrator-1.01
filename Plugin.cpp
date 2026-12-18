#include "Plugin.h"
#include "Editor.h"

static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout() {
    using namespace juce;
    StringArray names;
    for (auto& e : hc::environments()) names.add(String::fromUTF8(e.name));
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add(std::make_unique<AudioParameterChoice>(ParameterID { "env", 1 }, "Ambiente", names, 0));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "envAmount", 1 }, "Intensidad ambiente",
                                                NormalisableRange<float>(0, 100, 1), 100.0f));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { "correction", 1 }, String::fromUTF8("Corrección"), true));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "corrAmount", 1 }, String::fromUTF8("Intensidad corrección"),
                                                NormalisableRange<float>(0, 100, 1), 100.0f));
    l.add(std::make_unique<AudioParameterBool>(ParameterID { "mono", 1 }, "Mono", false));
    l.add(std::make_unique<AudioParameterFloat>(ParameterID { "output", 1 }, "Salida (dB)",
                                                NormalisableRange<float>(-24, 12, 0.1f), 0.0f));
    return l;
}

CalibradorProcessor::CalibradorProcessor()
    : AudioProcessor(BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
                                      .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      params(*this, nullptr, "params", makeLayout()) {}

hc::Settings CalibradorProcessor::readSettings() const {
    auto v = [this](const char* id) { return params.getRawParameterValue(id)->load(); };
    hc::Settings s;
    s.env = juce::roundToInt(v("env"));
    s.envAmount = v("envAmount") / 100.0f;
    s.correction = v("correction") > 0.5f;
    s.correctionAmount = v("corrAmount") / 100.0f;
    s.mono = v("mono") > 0.5f;
    s.outputDb = v("output");
    return s;
}

void CalibradorProcessor::prepareToPlay(double sampleRate, int) {
    engine.prepare(sampleRate, readSettings());
    engine.setProfile(getProfile());
}

bool CalibradorProcessor::isBusesLayoutSupported(const BusesLayout& l) const {
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void CalibradorProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;
    {
        const juce::SpinLock::ScopedTryLockType tl(lock);
        if (tl.isLocked() && hasPending) { engine.setProfile(pending); hasPending = false; }
    }
    engine.process(buffer.getWritePointer(0), buffer.getWritePointer(1),
                   buffer.getNumSamples(), readSettings());
}

void CalibradorProcessor::storeProfile(const hc::Profile& p, const juce::String& text, const juce::String& name) {
    { const juce::ScopedLock sl(infoLock); current = p; profileText = text; profileName = name; }
    const juce::SpinLock::ScopedLockType sl(lock);
    pending = p; hasPending = true;
}

bool CalibradorProcessor::loadProfileText(const juce::String& text, const juce::String& name) {
    hc::Profile p;
    if (!hc::parseProfile(text.toStdString(), p)) return false;
    storeProfile(p, text, name);
    return true;
}

void CalibradorProcessor::clearProfile() { storeProfile({}, {}, {}); }
hc::Profile CalibradorProcessor::getProfile() const { const juce::ScopedLock sl(infoLock); return current; }
juce::String CalibradorProcessor::getProfileName() const { const juce::ScopedLock sl(infoLock); return profileName; }

// El preset incluye el texto del perfil: funciona aunque se borre el archivo original.
std::unique_ptr<juce::XmlElement> CalibradorProcessor::createPreset() {
    auto xml = std::make_unique<juce::XmlElement>("CalibradorPreset");
    xml->setAttribute("version", 1);
    if (auto state = params.copyState().createXml()) xml->addChildElement(state.release());
    const juce::ScopedLock sl(infoLock);
    auto* p = xml->createNewChildElement("profile");
    p->setAttribute("name", profileName);
    p->setAttribute("data", profileText);
    return xml;
}

bool CalibradorProcessor::applyPreset(const juce::XmlElement& xml) {
    if (!xml.hasTagName("CalibradorPreset")) return false;
    if (auto* state = xml.getChildByName(params.state.getType()))
        params.replaceState(juce::ValueTree::fromXml(*state));
    if (auto* p = xml.getChildByName("profile"))
        if (!loadProfileText(p->getStringAttribute("data"), p->getStringAttribute("name")))
            clearProfile();
    return true;
}

void CalibradorProcessor::getStateInformation(juce::MemoryBlock& dest) {
    copyXmlToBinary(*createPreset(), dest);
}

void CalibradorProcessor::setStateInformation(const void* data, int size) {
    if (auto xml = getXmlFromBinary(data, size)) applyPreset(*xml);
}

juce::AudioProcessorEditor* CalibradorProcessor::createEditor() { return new CalibradorEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CalibradorProcessor(); }
