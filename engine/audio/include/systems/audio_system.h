#pragma once
#include "audio/sound_manager.h"
#include "components/audio_source.h"
#include "ecs/entity.h"
#include "ecs/system.h"

#include <functional>
#include <unordered_map>

// joue les AudioSource, place l'écouteur, coupe les sons des entités détruites
class AudioSystem : public ISystem {
public:
    // fallback : où on entend sans AudioListener (la caméra, fournie par le runtime)
    AudioSystem(SoundManager& sounds, std::function<glm::vec3()> fallback);

    void onUpdate(Registry& registry, float dt) override;
    void onStop(Registry& registry) override;

private:
    struct Tracked {
        Entity entity;
        SoundHandle handle;
        float bankVolume = 1.f;   // tiré par la banque au lancement
        float volume = 1.f;       // dernier AudioSource::volume appliqué
        glm::vec3 position{ 0.f };
    };

    void updateListener(Registry& registry);
    void start(Entity entity, const AudioSource& source, glm::vec3 position, bool spatial);
    void stop(uint32_t index, float fade);

    SoundManager& m_sounds;
    std::function<glm::vec3()> m_fallback;
    std::unordered_map<uint32_t, Tracked> m_tracked;   // par index d'entité
};
