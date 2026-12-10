// UDIVLAIZER — preset system: factory + user presets, categories, prev/next/random,
// save / save as / rename / delete, A/B comparison. Runs on the message thread only.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace udv
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;   // real (denormalised) values; others = default
};

const std::vector<FactoryPreset>& getFactoryPresets();

/** Artist modes (the ARTIST button): factory preset name, artist, short description (UTF-8). */
struct ArtistMode { const char* preset; const char* artist; const char* description; };
const std::vector<ArtistMode>& getArtistModes();
juce::StringArray presetCategories();

class PresetManager : public juce::ChangeBroadcaster
{
public:
    struct Preset
    {
        juce::String name, category;
        bool factory = true;
        int  factoryIndex = -1;
        juce::File file;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState& state);

    const std::vector<Preset>& getPresets() const noexcept { return presets; }
    int getCurrentIndex() const noexcept { return currentIndex; }
    juce::String getCurrentName() const;
    bool isCurrentFactory() const;
    bool isModified() const noexcept { return modified; }

    void loadPreset (int index);
    void next();
    void previous();
    void random();

    bool saveCurrent();
    bool saveAs (const juce::String& name, const juce::String& category);
    bool renameCurrent (const juce::String& newName);
    bool deleteCurrent();
    void refreshUserPresets();
    static juce::File getUserPresetDirectory();

    // A/B
    int  getABSlot() const noexcept { return abSlot; }
    void selectAB (int slot);
    void copyCurrentToOtherSlot();

    // persistence helpers (called from the processor)
    void restoreFromState();
    void markModified();
    /** Thread-safe: may be called from the audio thread (automation). */
    void noteParameterTouched() noexcept { if (! applying.load()) touched.store (true); }
    /** Message thread: turns pending touches into the "modified" state. */
    void pollModified() { if (touched.exchange (false)) markModified(); }

private:
    /** scope: "" = every parameter, "rv_" = reverb section only, "dl_" = delay section only. */
    void applyValues (const std::vector<std::pair<juce::String, float>>& realValues, bool resetOthers, const juce::String& scope = {});
public:
    /** Which parameters a factory preset of this category touches: reverb categories only the
        reverb section, "Delay" only the delay section, Init / Combo everything. */
    static juce::String scopeForCategory (const juce::String& category);
private:
    void applyParamTree (const juce::ValueTree& tree);
    juce::ValueTree captureParams() const;
    void setCurrent (int index);

    juce::AudioProcessorValueTreeState& apvts;
    std::vector<Preset> presets;
    int currentIndex = 0;
    bool modified = false;
    std::atomic<bool> applying { false }, touched { false };
    int abSlot = 0;
    juce::ValueTree abTrees[2];
};

} // namespace udv
