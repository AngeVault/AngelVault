#include "audio/sound_bank.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <sstream>

using json = nlohmann::ordered_json;

namespace {

std::filesystem::path u8path(const std::string& s) { return std::filesystem::path(std::u8string(s.begin(), s.end())); }

// un nombre ou [min, max]
FloatRange readRange(const json& j, float fallback) {
    if (j.is_number()) return { j.get<float>(), j.get<float>() };
    if (j.is_array() && j.size() == 2 && j[0].is_number() && j[1].is_number()) return { j[0].get<float>(), j[1].get<float>() };
    return { fallback, fallback };
}

json writeRange(const FloatRange& r) {
    if (r.min == r.max) return r.min;
    return json::array({ r.min, r.max });
}

const char* const kAttenuations[] = { "none", "inverse", "linear", "exponential" };

Attenuation readAttenuation(const std::string& name) {
    for (int i = 0; i < 4; ++i)
        if (name == kAttenuations[i]) return static_cast<Attenuation>(i);
    return Attenuation::Inverse;
}

}

bool SoundBank::loadFromFile(const std::string& path, std::string* error) {
    std::ifstream file(u8path(path), std::ios::binary);
    if (!file) {
        if (error) *error = "fichier introuvable : " + path;
        return false;
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return loadFromString(ss.str(), error);
}

bool SoundBank::loadFromString(const std::string& text, std::string* error) {
    const json j = json::parse(text, nullptr, false);
    if (!j.is_object()) {
        if (error) *error = "json invalide";
        return false;
    }
    SoundBank bank;
    bank.unitsPerMeter = std::max(j.value("unitsPerMeter", 1.f), 0.0001f);
    bank.flipY = j.value("flipY", false);

    if (const auto it = j.find("buses"); it != j.end() && it->is_array())
        for (const json& b : *it) {
            if (!b.is_object() || !b.contains("name")) continue;
            bank.buses.push_back({ b.value("name", ""), b.value("parent", ""), b.value("volume", 1.f) });
        }

    if (const auto it = j.find("sounds"); it != j.end() && it->is_object())
        for (const auto& [id, s] : it->items()) {
            if (!s.is_object()) continue;
            SoundDef def;
            // sans bloc spatial : 1 à 30 mètres, exprimés en unités du monde comme le reste de la banque
            def.spatial.minDistance = bank.unitsPerMeter;
            def.spatial.maxDistance = 30.f * bank.unitsPerMeter;
            if (const auto f = s.find("files"); f != s.end() && f->is_array()) {
                for (const json& file : *f)
                    if (file.is_string()) def.files.push_back(file.get<std::string>());
            } else if (s.contains("file") && s["file"].is_string()) {
                def.files.push_back(s["file"].get<std::string>());
            }
            def.bus = s.value("bus", "");
            if (s.contains("volume")) def.volume = readRange(s["volume"], 1.f);
            if (s.contains("pitch")) def.pitch = readRange(s["pitch"], 1.f);
            def.loop = s.value("loop", false);
            def.stream = s.value("stream", false);
            def.maxInstances = std::max(s.value("maxInstances", 0), 0);
            def.cooldown = std::max(s.value("cooldown", 0.f), 0.f);
            if (const auto sp = s.find("spatial"); sp != s.end() && sp->is_object()) {
                def.spatial.attenuation = readAttenuation(sp->value("attenuation", "inverse"));
                def.spatial.minDistance = sp->value("minDistance", def.spatial.minDistance);
                def.spatial.maxDistance = sp->value("maxDistance", def.spatial.maxDistance);
                def.spatial.rolloff = sp->value("rolloff", def.spatial.rolloff);
                def.spatial.doppler = sp->value("doppler", def.spatial.doppler);
            }
            bank.sounds[id] = std::move(def);
        }

    *this = std::move(bank);
    return true;
}

std::string SoundBank::toString() const {
    json j;
    j["unitsPerMeter"] = unitsPerMeter;
    j["flipY"] = flipY;
    j["buses"] = json::array();
    for (const BusDef& b : buses) {
        json jb{ { "name", b.name } };
        if (!b.parent.empty()) jb["parent"] = b.parent;
        jb["volume"] = b.volume;
        j["buses"].push_back(jb);
    }
    j["sounds"] = json::object();
    for (const auto& [id, def] : sounds) {
        json s;
        s["files"] = def.files;
        if (!def.bus.empty()) s["bus"] = def.bus;
        s["volume"] = writeRange(def.volume);
        s["pitch"] = writeRange(def.pitch);
        if (def.loop) s["loop"] = true;
        if (def.stream) s["stream"] = true;
        if (def.maxInstances > 0) s["maxInstances"] = def.maxInstances;
        if (def.cooldown > 0.f) s["cooldown"] = def.cooldown;
        s["spatial"] = {
            { "attenuation", kAttenuations[static_cast<int>(def.spatial.attenuation)] },
            { "minDistance", def.spatial.minDistance },
            { "maxDistance", def.spatial.maxDistance },
            { "rolloff", def.spatial.rolloff },
            { "doppler", def.spatial.doppler },
        };
        j["sounds"][id] = s;
    }
    return j.dump(2);
}

bool SoundBank::saveToFile(const std::string& path) const {
    std::ofstream file(u8path(path), std::ios::binary);
    if (!file) return false;
    file << toString() << '\n';
    return static_cast<bool>(file);
}
