#pragma once
#include "audio/sound_manager.h"
#include "components/audio_source.h"
#include "ecs/entity.h"
#include "ecs/system.h"

#include <functional>
#include <string>
#include <unordered_map>

// joue les AudioSource, place l'écouteur, coupe les sons des entités détruites
// et fond l'acoustique des bus vers l'AudioZone où se trouve l'écouteur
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

    // réglages d'acoustique d'un bus : chaîne passe-bas puis réverb
    struct Acoustics {
        float reverb = 0.f;
        float roomSize = 0.5f;
        float damping = 0.5f;
        float cutoff = 20000.f;
    };
    struct ZoneBus {
        Acoustics current;
        Acoustics applied;
        float fade = 1.f;   // celui de la dernière zone : sert aussi à en sortir
    };

    glm::vec3 updateListener(Registry& registry);
    void updateZones(Registry& registry, glm::vec3 ear, float dt);
    void start(Entity entity, const AudioSource& source, glm::vec3 position, bool spatial);
    void stop(uint32_t index, float fade);

    SoundManager& m_sounds;
    std::function<glm::vec3()> m_fallback;
    std::unordered_map<uint32_t, Tracked> m_tracked;   // par index d'entité
    std::unordered_map<std::string, ZoneBus> m_zoneBuses;   // par nom de bus
};
