// UDIVLAIZER — preset manager implementation.
#include "PresetManager.h"

namespace udv
{
namespace
{
    const juce::Identifier kPresetName ("presetName");
    const juce::Identifier kPresetIndexHint ("presetCategory");
    constexpr const char* kExt = ".udvpreset";
}

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    refreshUserPresets();
}

juce::File PresetManager::getUserPresetDirectory()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("UDIVLAIZER").getChildFile ("Presets");
}

void PresetManager::refreshUserPresets()
{
    const auto keepName = getCurrentName();
    presets.clear();
    const auto& bank = getFactoryPresets();
    for (int i = 0; i < (int) bank.size(); ++i)
        presets.push_back ({ bank[(size_t) i].name, bank[(size_t) i].category, true, i, {} });

    auto dir = getUserPresetDirectory();
    if (dir.isDirectory())
    {
        auto files = dir.findChildFiles (juce::File::findFiles, true, juce::String ("*") + kExt);
        files.sort();
        for (auto& f : files)
        {
            juce::String category = "User";
            if (auto xml = juce::XmlDocument::parse (f))
                category = xml->getStringAttribute ("category", "User");
            presets.push_back ({ f.getFileNameWithoutExtension(), category, false, -1, f });
        }
    }

    currentIndex = 0;
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == keepName) { currentIndex = i; break; }
    sendChangeMessage();
}

juce::String PresetManager::getCurrentName() const
{
    if (currentIndex >= 0 && currentIndex < (int) presets.size()) return presets[(size_t) currentIndex].name;
    return apvts.state.getProperty (kPresetName, "Init").toString();
}

bool PresetManager::isCurrentFactory() const
{
    return currentIndex >= 0 && currentIndex < (int) presets.size() && presets[(size_t) currentIndex].factory;
}

void PresetManager::setCurrent (int index)
{
    currentIndex = index;
    modified = false;
    apvts.state.setProperty (kPresetName, getCurrentName(), nullptr);
    sendChangeMessage();
}

juce::String PresetManager::scopeForCategory (const juce::String& category)
{
    if (category == "Init" || category == "Combo" || category == "Artist") return {};
    if (category == "Delay") return "dl_";
    return "rv_";
}

void PresetManager::applyValues (const std::vector<std::pair<juce::String, float>>& values, bool resetOthers, const juce::String& scope)
{
    auto inScope = [&scope] (const juce::String& id) { return scope.isEmpty() || id.startsWith (scope); };
    applying.store (true);
    if (auto* um = apvts.undoManager) um->beginNewTransaction ("Load preset");

    if (resetOthers)
        for (auto* p : apvts.processor.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                if (rp->paramID != "master_bypass" && inScope (rp->paramID) && rp->getValue() != rp->getDefaultValue())
                    rp->setValueNotifyingHost (rp->getDefaultValue());

    for (const auto& [id, v] : values)
        if (inScope (id))
            if (auto* rp = apvts.getParameter (id))
                if (const float nv = rp->convertTo0to1 (v); nv != rp->getValue())
                    rp->setValueNotifyingHost (nv);
    applying.store (false);
    touched.store (false);
}

void PresetManager::applyParamTree (const juce::ValueTree& tree)
{
    std::vector<std::pair<juce::String, float>> vals;
    for (const auto& child : tree)
        if (child.hasProperty ("id") && child.hasProperty ("value"))
            vals.push_back ({ child["id"].toString(), (float) child["value"] });
    applyValues (vals, false);
}

juce::ValueTree PresetManager::captureParams() const
{
    return apvts.copyState();
}

void PresetManager::loadPreset (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& p = presets[(size_t) index];

    if (p.factory)
    {
        std::vector<std::pair<juce::String, float>> vals;
        const auto& fp = getFactoryPresets()[(size_t) p.factoryIndex];
        for (const auto& [id, v] : fp.values) vals.push_back ({ id, v });
        applyValues (vals, true, scopeForCategory (fp.category));
    }
    else if (auto xml = juce::XmlDocument::parse (p.file))
    {
        if (auto* params = xml->getChildByName (apvts.state.getType()))
            applyParamTree (juce::ValueTree::fromXml (*params));
    }
    setCurrent (index);
}

void PresetManager::next()     { if (! presets.empty()) loadPreset ((currentIndex + 1) % (int) presets.size()); }
void PresetManager::previous() { if (! presets.empty()) loadPreset ((currentIndex - 1 + (int) presets.size()) % (int) presets.size()); }

void PresetManager::random()
{
    if (presets.size() < 2) return;
    auto& r = juce::Random::getSystemRandom();
    int i = currentIndex;
    while (i == currentIndex) i = r.nextInt ((int) presets.size());
    loadPreset (i);
}

bool PresetManager::saveAs (const juce::String& rawName, const juce::String& category)
{
    const auto name = juce::File::createLegalFileName (rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserPresetDirectory();
    if (! dir.createDirectory()) return false;

    juce::XmlElement root ("UDIVLAIZER_PRESET");
    root.setAttribute ("name", name);
    root.setAttribute ("category", category.isNotEmpty() ? category : "User");
    root.setAttribute ("version", JucePlugin_VersionString);
    if (auto stateXml = captureParams().createXml()) root.addChildElement (stateXml.release());

    auto file = dir.getChildFile (name + kExt);
    if (! root.writeTo (file)) return false;

    refreshUserPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        if (! presets[(size_t) i].factory && presets[(size_t) i].file == file) { setCurrent (i); break; }
    return true;
}

bool PresetManager::saveCurrent()
{
    if (isCurrentFactory() || currentIndex < 0) return false;
    const auto& p = presets[(size_t) currentIndex];
    return saveAs (p.name, p.category);
}

bool PresetManager::renameCurrent (const juce::String& newName)
{
    if (isCurrentFactory()) return false;
    const auto name = juce::File::createLegalFileName (newName.trim());
    if (name.isEmpty()) return false;
    auto& p = presets[(size_t) currentIndex];
    auto target = p.file.getSiblingFile (name + kExt);
    if (target.exists()) return false;

    if (auto xml = juce::XmlDocument::parse (p.file))
    {
        xml->setAttribute ("name", name);
        if (! xml->writeTo (target)) return false;
        p.file.deleteFile();
    }
    refreshUserPresets();
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].file == target) { setCurrent (i); break; }
    return true;
}

bool PresetManager::deleteCurrent()
{
    if (isCurrentFactory()) return false;
    if (! presets[(size_t) currentIndex].file.deleteFile()) return false;
    refreshUserPresets();
    setCurrent (0);
    return true;
}

void PresetManager::selectAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abTrees[abSlot] = captureParams();
    if (abTrees[slot].isValid()) applyParamTree (abTrees[slot]);
    abSlot = slot;
    sendChangeMessage();
}

void PresetManager::copyCurrentToOtherSlot()
{
    abTrees[1 - abSlot] = captureParams();
    sendChangeMessage();
}

void PresetManager::restoreFromState()
{
    const auto name = apvts.state.getProperty (kPresetName, "Init").toString();
    for (int i = 0; i < (int) presets.size(); ++i)
        if (presets[(size_t) i].name == name) { currentIndex = i; break; }
    sendChangeMessage();
}

void PresetManager::markModified()
{
    if (applying.load() || modified) return;
    modified = true;
    sendChangeMessage();
}

} // namespace udv
