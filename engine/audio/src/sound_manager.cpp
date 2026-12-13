#include "audio/sound_manager.h"

#include <algorithm>
#include <filesystem>
#include <iostream>
#include <unordered_set>

namespace {
// dans la lib du moteur : game.so voit la même instance
SoundManager* g_current = nullptr;

float pick(std::mt19937& rng, FloatRange r) {
    if (r.min == r.max) return r.min;
    return std::uniform_real_distribution<float>(std::min(r.min, r.max), std::max(r.min, r.max))(rng);
}
}

SoundManager* SoundManager::current() { return g_current; }

void SoundManager::setCurrent(SoundManager* manager) { g_current = manager; }

bool SoundManager::load(const std::string& bankPath, const std::string& baseDir) {
    SoundBank bank;
    std::string error;
    const bool ok = bank.loadFromFile(bankPath, &error);
    if (!ok) std::cerr << "[audio] banque : " << error << "\n";
    setBank(bank, baseDir);
    return ok;
}

void SoundManager::setBank(const SoundBank& bank, const std::string& baseDir) {
    stopAll();
    m_engine.unloadAll();
    m_bank = bank;
    m_baseDir = baseDir;
    m_playing.clear();
    for (const BusDef& b : m_bank.buses) {
        const auto parent = m_engine.findBus(b.parent);
        const BusHandle bus = b.name == "master" ? m_engine.master() : m_engine.createBus(b.name, parent.value_or(m_engine.master()));
        m_engine.setBusVolume(bus, b.volume);
    }
    // décodés maintenant : pas de lecture disque au premier coup d'épée
    for (const auto& [id, def] : m_bank.sounds)
        if (!def.stream)
            for (const std::string& file : def.files) m_engine.preload(resolve(file));
}

void SoundManager::update(float dt) {
    m_time += dt;
    m_engine.update();
}

SoundHandle SoundManager::play(const std::string& id) { return start(id, nullptr, 0.f); }

SoundHandle SoundManager::play(const std::string& id, glm::vec3 position) { return start(id, &position, 0.f); }

SoundHandle SoundManager::start(const std::string& id, const glm::vec3* position, float fadeIn) {
    const auto it = m_bank.sounds.find(id);
    if (it == m_bank.sounds.end() || it->second.files.empty()) {
        static std::unordered_set<std::string> warned;
        if (warned.insert(id).second) std::cerr << "[audio] son inconnu : " << id << "\n";
        return {};
    }
    const SoundDef& def = it->second;
    Playing& playing = m_playing[id];
    if (def.cooldown > 0.f && m_time - playing.lastPlay < def.cooldown) return {};

    std::erase_if(playing.handles, [this](SoundHandle h) { return !m_engine.exists(h); });
    if (def.maxInstances > 0)
        while (static_cast<int>(playing.handles.size()) >= def.maxInstances) {
            m_engine.stop(playing.handles.front());
            playing.handles.erase(playing.handles.begin());
        }

    // jamais deux fois de suite le même fichier quand il y a le choix
    int file = 0;
    if (def.files.size() > 1) {
        file = std::uniform_int_distribution<int>(0, static_cast<int>(def.files.size()) - 2)(m_rng);
        if (file >= playing.lastFile && playing.lastFile >= 0) ++file;
    }

    PlayParams params;
    params.bus = m_engine.findBus(def.bus).value_or(m_engine.master());
    params.volume = pick(m_rng, def.volume);
    params.pitch = pick(m_rng, def.pitch);
    params.loop = def.loop;
    params.stream = def.stream;
    params.fadeIn = fadeIn;
    if (position) {
        // distances de la banque en unités du monde, le moteur audio compte en mètres
        const float upm = m_bank.unitsPerMeter;
        params.spatial = def.spatial;
        params.spatial.enabled = true;
        params.spatial.minDistance /= upm;
        params.spatial.maxDistance /= upm;
        params.position = toAudio(*position);
    }

    const SoundHandle handle = m_engine.play(resolve(def.files[file]), params);
    if (!handle.valid()) return {};
    playing.handles.push_back(handle);
    playing.lastPlay = m_time;
    playing.lastFile = file;
    return handle;
}

void SoundManager::stop(SoundHandle sound, float fadeOut) { m_engine.stop(sound, fadeOut); }

void SoundManager::stopAll() {
    m_engine.stopAll();
    m_music = {};
    m_musicId.clear();
}

void SoundManager::setPosition(SoundHandle sound, glm::vec3 position, glm::vec3 velocity) {
    if (m_bank.flipY) velocity.y = -velocity.y;
    m_engine.setPosition(sound, toAudio(position), velocity / m_bank.unitsPerMeter);
}

void SoundManager::setListener(glm::vec3 position) { m_engine.setListener(toAudio(position)); }

void SoundManager::playMusic(const std::string& id, float fade) {
    if (id == m_musicId && m_engine.exists(m_music)) return;
    m_engine.stop(m_music, fade);
    m_music = start(id, nullptr, fade);
    m_musicId = m_music.valid() ? id : std::string();
}

void SoundManager::stopMusic(float fade) {
    m_engine.stop(m_music, fade);
    m_music = {};
    m_musicId.clear();
}

void SoundManager::setBusVolume(const std::string& bus, float volume) {
    if (const auto b = m_engine.findBus(bus)) m_engine.setBusVolume(*b, volume);
}

float SoundManager::busVolume(const std::string& bus) const {
    const auto b = m_engine.findBus(bus);
    return b ? m_engine.busVolume(*b) : 0.f;
}

glm::vec3 SoundManager::toAudio(glm::vec3 p) const {
    if (m_bank.flipY) p.y = -p.y;
    return p / m_bank.unitsPerMeter;
}

std::string SoundManager::resolve(const std::string& file) const {
    namespace fs = std::filesystem;
    auto u8 = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
    fs::path path = u8(file);
    if (path.is_relative() && !m_baseDir.empty()) path = u8(m_baseDir) / path;
    const std::u8string full = path.lexically_normal().generic_u8string();
    return std::string(full.begin(), full.end());
}
