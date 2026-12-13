#pragma once
#include "audio/audio_engine.h"
#include "audio/sound_bank.h"

#include <random>
#include <string>
#include <unordered_map>
#include <vector>

// joue les ids de la banque sur un AudioEngine, positions et distances en unités du monde (pixels en 2d)
class SoundManager {
public:
    explicit SoundManager(AudioEngine& engine) : m_engine(engine) {}

    // chemins des fichiers relatifs à baseDir (dossier du projet)
    bool load(const std::string& bankPath, const std::string& baseDir);
    void setBank(const SoundBank& bank, const std::string& baseDir);
    const SoundBank& bank() const { return m_bank; }
    AudioEngine& engine() { return m_engine; }

    void update(float dt);

    SoundHandle play(const std::string& id);
    SoundHandle play(const std::string& id, glm::vec3 position);
    void stop(SoundHandle sound, float fadeOut = 0.f);
    void stopAll();
    void setPosition(SoundHandle sound, glm::vec3 position, glm::vec3 velocity = glm::vec3(0.f));
    void setListener(glm::vec3 position);

    // une seule musique : la nouvelle remplace l'ancienne en fondu croisé
    void playMusic(const std::string& id, float fade = 1.f);
    void stopMusic(float fade = 1.f);
    const std::string& music() const { return m_musicId; }

    void setBusVolume(const std::string& bus, float volume);
    float busVolume(const std::string& bus) const;

    static SoundManager* current();
    static void setCurrent(SoundManager* manager);

private:
    struct Playing {
        std::vector<SoundHandle> handles;
        float lastPlay = -1e9f;
        int lastFile = -1;
    };

    SoundHandle start(const std::string& id, const glm::vec3* position, float fadeIn);
    glm::vec3 toAudio(glm::vec3 p) const;
    std::string resolve(const std::string& file) const;

    AudioEngine& m_engine;
    SoundBank m_bank;
    std::string m_baseDir;
    std::unordered_map<std::string, Playing> m_playing;
    std::mt19937 m_rng{ std::random_device{}() };
    float m_time = 0.f;
    SoundHandle m_music;
    std::string m_musicId;
};
