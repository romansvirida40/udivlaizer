// UDIVLAIZER — factory preset bank. Values are real units; unspecified parameters use defaults.
// Reverb algorithm indices follow ReverbAlgorithms.h, delay modes/styles follow DelayEngine.h.
#include "PresetManager.h"

namespace udv
{
juce::StringArray presetCategories()
{
    return { "Init", "Room", "Hall", "Plate", "Chamber", "Cathedral", "Sanctuary", "Palace", "Ambience", "Space", "Delay", "Combo", "Artist" };
}

const std::vector<FactoryPreset>& getFactoryPresets()
{
    // shorthand
    constexpr float off = 0.0f;
    static const std::vector<FactoryPreset> bank =
    {
        { "Init", "Init", {} },

        // ---------------- Room
        { "Modern Room", "Room", { {"rv_algo", 2}, {"rv_decay", 0.8f}, {"rv_size", 0.35f}, {"rv_mix", 0.25f}, {"rv_predelay", 4}, {"rv_color", 2}, {"dl_on", off} } },
        { "Drum Room", "Room", { {"rv_algo", 12}, {"rv_decay", 0.6f}, {"rv_size", 0.45f}, {"rv_mix", 0.3f}, {"rv_attack", 0.1f}, {"rv_bass_mult", 0.8f}, {"rv_high_cut", 9000}, {"dl_on", off} } },
        { "80s Gated Snare", "Room", { {"rv_algo", 14}, {"rv_decay", 0.9f}, {"rv_size", 0.4f}, {"rv_attack", 0.45f}, {"rv_mix", 0.35f}, {"rv_color", 1}, {"rv_late_diff", 0.8f}, {"dl_on", off} } },
        { "Reverse Swell", "Room", { {"rv_algo", 14}, {"rv_decay", 2.2f}, {"rv_size", 0.7f}, {"rv_attack", 0.95f}, {"rv_mix", 0.4f}, {"rv_color", 2}, {"dl_on", off} } },

        // ---------------- Hall
        { "Concert Hall", "Hall", { {"rv_algo", 0}, {"rv_decay", 2.8f}, {"rv_size", 0.6f}, {"rv_mix", 0.3f}, {"rv_predelay", 22}, {"dl_on", off} } },
        { "Bright Vocal Hall", "Hall", { {"rv_algo", 7}, {"rv_decay", 2.2f}, {"rv_size", 0.55f}, {"rv_mix", 0.28f}, {"rv_predelay", 35}, {"rv_low_cut", 180}, {"rv_high_shelf", -3}, {"dl_on", off} } },
        { "Vintage 70s Hall", "Hall", { {"rv_algo", 0}, {"rv_decay", 3.5f}, {"rv_size", 0.7f}, {"rv_mix", 0.32f}, {"rv_color", 0}, {"rv_mod_depth", 0.2f}, {"dl_on", off} } },
        { "Dirty Hall", "Hall", { {"rv_algo", 9}, {"rv_decay", 4.0f}, {"rv_size", 0.75f}, {"rv_mix", 0.35f}, {"rv_color", 1}, {"rv_mod_depth", 0.6f}, {"dl_on", off} } },
        { "Chaotic Hall", "Hall", { {"rv_algo", 16}, {"rv_decay", 5.0f}, {"rv_size", 0.8f}, {"rv_mix", 0.38f}, {"rv_mod_depth", 0.7f}, {"rv_mod_rate", 0.4f}, {"dl_on", off} } },

        // ---------------- Plate
        { "Classic Plate", "Plate", { {"rv_algo", 1}, {"rv_decay", 1.8f}, {"rv_size", 0.5f}, {"rv_mix", 0.3f}, {"rv_predelay", 12}, {"rv_color", 1}, {"dl_on", off} } },
        { "Smooth Vocal Plate", "Plate", { {"rv_algo", 11}, {"rv_decay", 2.4f}, {"rv_size", 0.6f}, {"rv_mix", 0.27f}, {"rv_predelay", 40}, {"rv_low_cut", 200}, {"dl_on", off} } },
        { "Dirty Plate", "Plate", { {"rv_algo", 10}, {"rv_decay", 2.0f}, {"rv_size", 0.55f}, {"rv_mix", 0.33f}, {"rv_color", 0}, {"dl_on", off} } },

        // ---------------- Chamber
        { "Stone Chamber", "Chamber", { {"rv_algo", 3}, {"rv_decay", 1.6f}, {"rv_size", 0.5f}, {"rv_mix", 0.3f}, {"rv_high_shelf", -8}, {"dl_on", off} } },
        { "Chaotic Chamber", "Chamber", { {"rv_algo", 15}, {"rv_decay", 2.3f}, {"rv_size", 0.6f}, {"rv_mix", 0.33f}, {"rv_mod_depth", 0.6f}, {"dl_on", off} } },

        // ---------------- Cathedral
        { "Cathedral", "Cathedral", { {"rv_algo", 18}, {"rv_decay", 7.5f}, {"rv_size", 0.9f}, {"rv_mix", 0.4f}, {"rv_predelay", 45}, {"rv_bass_mult", 1.4f}, {"dl_on", off} } },
        { "Endless Nave", "Cathedral", { {"rv_algo", 18}, {"rv_decay", 25.0f}, {"rv_size", 1.0f}, {"rv_mix", 0.5f}, {"rv_attack", 0.6f}, {"rv_high_shelf", -10}, {"dl_on", off} } },

        // ---------------- Sanctuary
        { "Sanctuary", "Sanctuary", { {"rv_algo", 8}, {"rv_decay", 4.5f}, {"rv_size", 0.75f}, {"rv_mix", 0.35f}, {"rv_color", 1}, {"dl_on", off} } },
        { "Digital 80s Bloom", "Sanctuary", { {"rv_algo", 8}, {"rv_decay", 6.0f}, {"rv_size", 0.85f}, {"rv_mix", 0.4f}, {"rv_attack", 0.7f}, {"rv_color", 1}, {"rv_mod_depth", 0.55f}, {"dl_on", off} } },

        // ---------------- Palace
        { "Palace", "Palace", { {"rv_algo", 19}, {"rv_decay", 5.0f}, {"rv_size", 0.85f}, {"rv_mix", 0.36f}, {"rv_predelay", 30}, {"dl_on", off} } },
        { "Grand Ballroom", "Palace", { {"rv_algo", 19}, {"rv_decay", 3.2f}, {"rv_size", 0.65f}, {"rv_mix", 0.3f}, {"rv_early_diff", 0.5f}, {"rv_er_level", 1.5f}, {"dl_on", off} } },

        // ---------------- Ambience
        { "Subtle Ambience", "Ambience", { {"rv_algo", 6}, {"rv_decay", 0.5f}, {"rv_size", 0.3f}, {"rv_mix", 0.2f}, {"dl_on", off} } },
        { "Dialog Space", "Ambience", { {"rv_algo", 6}, {"rv_decay", 0.35f}, {"rv_size", 0.2f}, {"rv_mix", 0.15f}, {"rv_low_cut", 150}, {"dl_on", off} } },

        // ---------------- Space
        { "Random Space", "Space", { {"rv_algo", 4}, {"rv_decay", 8.0f}, {"rv_size", 0.85f}, {"rv_mix", 0.45f}, {"rv_mod_depth", 0.7f}, {"dl_on", off} } },
        { "Chorus Cloud", "Space", { {"rv_algo", 5}, {"rv_decay", 6.0f}, {"rv_size", 0.8f}, {"rv_mix", 0.42f}, {"rv_mod_depth", 0.8f}, {"rv_mod_rate", 0.9f}, {"dl_on", off} } },
        { "Smooth Infinity", "Space", { {"rv_algo", 13}, {"rv_decay", 40.0f}, {"rv_size", 1.0f}, {"rv_mix", 0.5f}, {"rv_attack", 0.8f}, {"rv_high_shelf", -12}, {"dl_on", off} } },
        { "Chaotic Neutral", "Space", { {"rv_algo", 17}, {"rv_decay", 10.0f}, {"rv_size", 0.9f}, {"rv_mix", 0.45f}, {"rv_mod_depth", 0.9f}, {"dl_on", off} } },

        // ---------------- Delay
        { "Tape Echo 1/8D", "Delay", { {"rv_on", off}, {"dl_mode", 0}, {"dl_style", 0}, {"dl_division", 10}, {"dl_feedback", 0.42f}, {"dl_mix", 0.3f}, {"dl_age", 0.3f} } },
        { "Ping Pong Quarter", "Delay", { {"rv_on", off}, {"dl_mode", 1}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.45f}, {"dl_mix", 0.28f} } },
        { "Chrome Slapback", "Delay", { {"rv_on", off}, {"dl_mode", 12}, {"dl_style", 0}, {"dl_sync", off}, {"dl_time", 95}, {"dl_feedback", 0.1f}, {"dl_mix", 0.3f} } },
        { "BBD Chorus Echo", "Delay", { {"rv_on", off}, {"dl_mode", 2}, {"dl_style", 1}, {"dl_division", 8}, {"dl_spread", 0.2f}, {"dl_feedback", 0.5f}, {"dl_wow", 0.4f}, {"dl_mix", 0.3f} } },
        { "Ducked Vocal Delay", "Delay", { {"rv_on", off}, {"dl_mode", 9}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.4f}, {"dl_duck", 0.8f}, {"dl_mix", 0.35f} } },
        { "Clarity Lead", "Delay", { {"rv_on", off}, {"dl_mode", 8}, {"dl_style", 1}, {"dl_division", 10}, {"dl_spread", 0.33f}, {"dl_feedback", 0.35f}, {"dl_duck", 0.7f}, {"dl_mix", 0.3f} } },
        { "Shimmer Octave", "Delay", { {"rv_on", off}, {"dl_mode", 5}, {"dl_style", 3}, {"dl_division", 11}, {"dl_pitch", 12}, {"dl_feedback", 0.55f}, {"dl_diff_amount", 0.4f}, {"dl_mix", 0.35f} } },
        { "Reverse Dream", "Delay", { {"rv_on", off}, {"dl_mode", 6}, {"dl_style", 1}, {"dl_division", 14}, {"dl_feedback", 0.35f}, {"dl_mix", 0.4f} } },
        { "Ghost Trails", "Delay", { {"rv_on", off}, {"dl_mode", 4}, {"dl_style", 3}, {"dl_division", 10}, {"dl_feedback", 0.6f}, {"dl_detune", 12}, {"dl_mix", 0.35f} } },
        { "LoFi Cassette", "Delay", { {"rv_on", off}, {"dl_mode", 11}, {"dl_style", 0}, {"dl_division", 11}, {"dl_feedback", 0.5f}, {"dl_age", 0.6f}, {"dl_era", 0.3f}, {"dl_mix", 0.35f} } },
        { "Quad Rhythm", "Delay", { {"rv_on", off}, {"dl_mode", 3}, {"dl_style", 4}, {"dl_division", 11}, {"dl_feedback", 0.35f}, {"dl_mix", 0.3f},
                                    {"dl_tap1_time", 1.0f}, {"dl_tap2_time", 0.75f}, {"dl_tap3_time", 0.5f}, {"dl_tap4_time", 0.375f} } },
        { "Analog Drift", "Delay", { {"rv_on", off}, {"dl_mode", 13}, {"dl_style", 2}, {"dl_ratio", 3}, {"dl_division", 8}, {"dl_feedback", 0.5f}, {"dl_age", 0.5f}, {"dl_mix", 0.3f} } },
        { "Self-Oscillation", "Delay", { {"rv_on", off}, {"dl_mode", 0}, {"dl_style", 0}, {"dl_division", 10}, {"dl_feedback", 1.05f}, {"dl_drive", 0.6f}, {"dl_mix", 0.3f} } },
        { "Diffuse Echo Wash", "Delay", { {"rv_on", off}, {"dl_mode", 1}, {"dl_style", 3}, {"dl_division", 10}, {"dl_feedback", 0.7f}, {"dl_diff_amount", 0.85f}, {"dl_diff_size", 0.7f}, {"dl_mix", 0.35f} } },

        { "Swing Slap 1/8", "Delay", { {"rv_on", off}, {"dl_mode", 0}, {"dl_style", 0}, {"dl_division", 8}, {"dl_groove", 0.5f}, {"dl_feedback", 0.45f}, {"dl_mix", 0.3f} } },
        { "Shuffle Ping Pong", "Delay", { {"rv_on", off}, {"dl_mode", 12}, {"dl_style", 3}, {"dl_division", 8}, {"dl_groove", 0.6f}, {"dl_accent", 0.4f}, {"dl_feedback", 0.5f}, {"dl_mix", 0.3f} } },
        { "Lazy Drag Vocal", "Delay", { {"rv_on", off}, {"dl_mode", 9}, {"dl_style", 1}, {"dl_division", 11}, {"dl_feel", 0.5f}, {"dl_spread", 0.15f}, {"dl_duck", 0.7f}, {"dl_feedback", 0.38f}, {"dl_mix", 0.32f} } },
        { "Bouncing Ball", "Delay", { {"rv_on", off}, {"dl_mode", 1}, {"dl_style", 5}, {"dl_rhythm_pattern", 8}, {"dl_repeats", 12}, {"dl_shape", -0.6f}, {"dl_division", 5}, {"dl_feedback", 0.0f}, {"dl_mix", 0.35f} } },
        { "Clave Machine", "Delay", { {"rv_on", off}, {"dl_mode", 3}, {"dl_style", 5}, {"dl_rhythm_pattern", 4}, {"dl_repeats", 5}, {"dl_division", 5}, {"dl_feedback", 0.35f}, {"dl_mix", 0.3f} } },
        { "Telephone Echo", "Delay", { {"rv_on", off}, {"dl_mode", 14}, {"dl_style", 0}, {"dl_division", 10}, {"dl_feedback", 0.45f}, {"dl_mix", 0.35f} } },
        { "Old Radio", "Delay", { {"rv_on", off}, {"dl_mode", 15}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.5f}, {"dl_age", 0.5f}, {"dl_mix", 0.35f} } },
        { "Oil Can Wobble", "Delay", { {"rv_on", off}, {"dl_mode", 16}, {"dl_style", 0}, {"dl_division", 10}, {"dl_feedback", 0.55f}, {"dl_wow", 0.5f}, {"dl_mix", 0.35f} } },
        { "Cheap Cassette", "Delay", { {"rv_on", off}, {"dl_mode", 17}, {"dl_style", 1}, {"dl_division", 8}, {"dl_feedback", 0.45f}, {"dl_age", 0.6f}, {"dl_mix", 0.3f} } },
        { "Fuzz Repeats", "Delay", { {"rv_on", off}, {"dl_mode", 18}, {"dl_style", 3}, {"dl_division", 10}, {"dl_feedback", 0.6f}, {"dl_drive", 0.7f}, {"dl_mix", 0.3f} } },
        { "Ambient Echo Wash", "Delay", { {"rv_on", off}, {"dl_mode", 19}, {"dl_style", 3}, {"dl_division", 13}, {"dl_feedback", 0.72f}, {"dl_prime", 1.0f}, {"dl_mix", 0.4f} } },

        // ---------------- Combo (reverb + delay)
        { "Echo Into Hall", "Combo", { {"routing", 2}, {"rv_algo", 0}, {"rv_decay", 3.0f}, {"rv_mix", 0.3f}, {"dl_mode", 0}, {"dl_style", 3}, {"dl_division", 10}, {"dl_feedback", 0.4f}, {"dl_mix", 0.3f} } },
        { "Plate Then Tape", "Combo", { {"routing", 1}, {"rv_algo", 1}, {"rv_decay", 1.6f}, {"rv_mix", 0.3f}, {"dl_mode", 12}, {"dl_style", 1}, {"dl_division", 8}, {"dl_spread", 0.25f}, {"dl_feedback", 0.35f}, {"dl_mix", 0.25f} } },
        { "Ambient Pad Machine", "Combo", { {"routing", 0}, {"rv_algo", 13}, {"rv_decay", 12.0f}, {"rv_size", 0.95f}, {"rv_mix", 0.45f}, {"dl_mode", 4}, {"dl_style", 3}, {"dl_division", 13}, {"dl_feedback", 0.65f}, {"dl_mix", 0.35f} } },
        { "Cathedral Shimmer", "Combo", { {"routing", 2}, {"rv_algo", 18}, {"rv_decay", 9.0f}, {"rv_mix", 0.45f}, {"dl_mode", 5}, {"dl_pitch", 12}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.5f}, {"dl_mix", 0.3f} } },
        { "Vintage Studio", "Combo", { {"routing", 1}, {"rv_algo", 3}, {"rv_color", 0}, {"rv_decay", 1.4f}, {"rv_mix", 0.25f}, {"dl_mode", 2}, {"dl_style", 0}, {"dl_division", 8}, {"dl_feedback", 0.3f}, {"dl_mix", 0.22f} } },
        { "Sanctuary Echoes", "Combo", { {"routing", 0}, {"rv_algo", 8}, {"rv_decay", 5.0f}, {"rv_mix", 0.38f}, {"dl_mode", 7}, {"dl_style", 4}, {"dl_division", 11}, {"dl_feedback", 0.45f}, {"dl_mix", 0.3f} } },

        // ---------------- Artist modes: reverb + delay "in the style of" (an interpretation of the
        // genre sound, not the artists' actual sessions). Vocal-insert levels; both engines set.
        { "Nettspend Type", "Artist", { {"routing", 0}, {"wide", 0.35f},
            {"rv_algo", 11}, {"rv_decay", 0.9f}, {"rv_size", 0.35f}, {"rv_mix", 0.22f}, {"rv_predelay", 10}, {"rv_low_cut", 220},
            {"dl_mode", 1}, {"dl_style", 1}, {"dl_division", 8}, {"dl_spread", 0.35f}, {"dl_feedback", 0.25f}, {"dl_mix", 0.18f},
            {"dl_low_cut", 300}, {"dl_high_cut", 8000}, {"dl_duck", 0.4f} } },
        { "OsamaSon Type", "Artist", { {"routing", 1}, {"wide", 0.2f},
            {"rv_algo", 10}, {"rv_decay", 0.7f}, {"rv_size", 0.3f}, {"rv_mix", 0.18f}, {"rv_color", 1}, {"rv_low_cut", 300},
            {"dl_mode", 18}, {"dl_style", 0}, {"dl_division", 8}, {"dl_feedback", 0.3f}, {"dl_drive", 0.7f}, {"dl_mix", 0.2f},
            {"dl_low_cut", 400}, {"dl_high_cut", 6000} } },
        { "FENDIGLOCK Type", "Artist", { {"routing", 0}, {"wide", 0.4f},
            {"rv_algo", 7}, {"rv_decay", 2.2f}, {"rv_size", 0.55f}, {"rv_mix", 0.25f}, {"rv_predelay", 25}, {"rv_low_cut", 250}, {"rv_mod_depth", 0.3f},
            {"dl_mode", 0}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.35f}, {"dl_age", 0.25f}, {"dl_mix", 0.2f}, {"dl_low_cut", 300} } },
        { "AUGUST Type", "Artist", { {"routing", 2}, {"wide", 0.3f},
            {"rv_algo", 9}, {"rv_decay", 3.5f}, {"rv_size", 0.75f}, {"rv_mix", 0.32f}, {"rv_color", 0}, {"rv_high_shelf", -6}, {"rv_mod_depth", 0.4f},
            {"dl_mode", 17}, {"dl_style", 0}, {"dl_division", 13}, {"dl_feedback", 0.45f}, {"dl_wow", 0.4f}, {"dl_mix", 0.22f} } },
        { "Pittkiid Type", "Artist", { {"routing", 0}, {"wide", 0.45f},
            {"rv_algo", 5}, {"rv_decay", 4.0f}, {"rv_size", 0.7f}, {"rv_mix", 0.3f}, {"rv_predelay", 20}, {"rv_low_cut", 250},
            {"dl_mode", 4}, {"dl_style", 3}, {"dl_division", 10}, {"dl_feedback", 0.4f}, {"dl_detune", 8}, {"dl_mix", 0.2f} } },
        { "pradabagshawty Type", "Artist", { {"routing", 0}, {"wide", 0.3f},
            {"rv_algo", 13}, {"rv_decay", 3.0f}, {"rv_size", 0.7f}, {"rv_mix", 0.3f}, {"rv_predelay", 30}, {"rv_low_cut", 250}, {"rv_high_shelf", -3}, {"rv_mod_depth", 0.5f},
            {"dl_mode", 1}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.35f}, {"dl_diff_amount", 0.4f}, {"dl_mix", 0.18f}, {"dl_duck", 0.5f} } },
        { "Ken Carson Type", "Artist", { {"routing", 0}, {"wide", 0.25f},
            {"rv_algo", 12}, {"rv_decay", 0.8f}, {"rv_size", 0.3f}, {"rv_mix", 0.18f}, {"rv_low_cut", 300}, {"rv_high_cut", 9000},
            {"dl_mode", 3}, {"dl_style", 0}, {"dl_division", 5}, {"dl_feedback", 0.2f}, {"dl_mix", 0.15f}, {"dl_low_cut", 350} } },
        { "Yeat Type", "Artist", { {"routing", 0}, {"wide", 0.4f},
            {"rv_algo", 11}, {"rv_decay", 1.6f}, {"rv_size", 0.45f}, {"rv_mix", 0.2f}, {"rv_low_cut", 250},
            {"dl_mode", 3}, {"dl_style", 3}, {"dl_division", 11}, {"dl_feedback", 0.55f}, {"dl_diff_amount", 0.3f}, {"dl_mix", 0.25f}, {"dl_low_cut", 350}, {"dl_duck", 0.5f} } },
        { "Destroy Lonely Type", "Artist", { {"routing", 2}, {"wide", 0.35f},
            {"rv_algo", 13}, {"rv_decay", 5.0f}, {"rv_size", 0.8f}, {"rv_mix", 0.35f}, {"rv_color", 0}, {"rv_low_cut", 200},
            {"dl_mode", 13}, {"dl_style", 1}, {"dl_division", 10}, {"dl_spread", 0.3f}, {"dl_feedback", 0.5f}, {"dl_mix", 0.22f} } },
        { "Che Type", "Artist", { {"routing", 1}, {"wide", 0.3f},
            {"rv_algo", 14}, {"rv_decay", 0.9f}, {"rv_size", 0.4f}, {"rv_mix", 0.25f}, {"rv_low_cut", 300},
            {"dl_mode", 18}, {"dl_style", 3}, {"dl_division", 8}, {"dl_feedback", 0.35f}, {"dl_drive", 0.5f}, {"dl_mix", 0.18f}, {"dl_low_cut", 400} } },
        { "fakemink Type", "Artist", { {"routing", 0}, {"wide", 0.2f},
            {"rv_algo", 6}, {"rv_decay", 0.6f}, {"rv_size", 0.25f}, {"rv_mix", 0.2f},
            {"dl_mode", 11}, {"dl_style", 0}, {"dl_division", 3}, {"dl_feedback", 0.3f}, {"dl_mix", 0.2f}, {"dl_high_cut", 7000} } },
        { "Playboi Carti Type", "Artist", { {"routing", 1}, {"wide", 0.3f},
            {"rv_algo", 9}, {"rv_decay", 2.5f}, {"rv_size", 0.6f}, {"rv_mix", 0.2f}, {"rv_low_cut", 250},
            {"dl_mode", 2}, {"dl_style", 0}, {"dl_division", 8}, {"dl_feedback", 0.45f}, {"dl_drive", 0.4f}, {"dl_mix", 0.2f} } },
    };
    return bank;
}

const std::vector<ArtistMode>& getArtistModes()
{
    static const std::vector<ArtistMode> modes =
    {
        { "Nettspend Type",      "Nettspend",      "короткий глянцевый плейт 0.9 с + стерео-эхо 1/8, шире" },
        { "OsamaSon Type",       "OsamaSon",       "грязный короткий плейт + перегруженное эхо 1/8 (Fuzz)" },
        { "FENDIGLOCK Type",     "FENDIGLOCK",     "светлый зал 2.2 с + плёночный пинг-понг 1/4 (клауд / плагг)" },
        { "AUGUST Type",         "AUGUST",         "тёмный грязный зал 3.5 с + дешёвая плёнка 1/4D (гот / эмо)" },
        { "Pittkiid Type",       "Pittkiid",       "хорус-пространство 4 с + призрачный пинг-понг 1/8D" },
        { "pradabagshawty Type", "pradabagshawty", "мягкое облако 3 с + чистый пинг-понг 1/4 (dream plugg)" },
        { "Ken Carson Type",     "Ken Carson",     "плотная комната 0.8 с + цифровое эхо 1/16 (rage)" },
        { "Yeat Type",           "Yeat",           "плейт 1.6 с + длинные синхронные повторы 1/4" },
        { "Destroy Lonely Type", "Destroy Lonely", "тёмное размытое облако 5 с + аналоговое эхо 1/8D" },
        { "Che Type",            "Che",            "металлический нелинейный хвост + перегруженный пинг-понг" },
        { "fakemink Type",       "fakemink",       "маленькая комната + lo-fi стаккато 1/16T" },
        { "Playboi Carti Type",  "Playboi Carti",  "грязный зал 2.5 с + BBD-эхо 1/8 с перегрузом" },
    };
    return modes;
}

} // namespace udv
