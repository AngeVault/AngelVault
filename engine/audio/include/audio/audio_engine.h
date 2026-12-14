#pragma once
#include <glm/vec3.hpp>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <variant>

// générationnel : un son recyclé rend l'ancien handle invalide au lieu de pointer sur un autre son
struct SoundHandle {
    uint32_t index = 0;
    uint32_t generation = 0;
    bool valid() const { return generation != 0; }
    bool operator==(const SoundHandle&) const = default;
};

// 0 = master
struct BusHandle {
    uint32_t index = 0;
    bool operator==(const BusHandle&) const = default;
};

enum class Attenuation { None, Inverse, Linear, Exponential };

// distances en mètres, la conversion depuis les pixels se fait côté ecs
struct SpatialParams {
    bool enabled = false;
    Attenuation attenuation = Attenuation::Inverse;
    float minDistance = 1.f;
    float maxDistance = 30.f;
    float rolloff = 1.f;
    float doppler = 0.f;
};

struct PlayParams {
    BusHandle bus;
    float volume = 1.f;
    float pitch = 1.f;
    float pan = 0.f;
    bool loop = false;
    bool stream = false;   // musique : lue depuis le disque au lieu d'être décodée en mémoire
    float fadeIn = 0.f;    // secondes
    glm::vec3 position{ 0.f };
    SpatialParams spatial;
};

struct LowPass { float cutoff = 1000.f; uint32_t order = 2; };
struct HighPass { float cutoff = 200.f; uint32_t order = 2; };
struct Delay { float time = 0.3f; float decay = 0.4f; float wet = 0.5f; float dry = 1.f; };
// roomSize et damping de 0 à 1, wet et dry en gain linéaire
struct Reverb { float roomSize = 0.5f; float damping = 0.25f; float wet = 0.3f; float dry = 1.f; float width = 1.f; };
using AudioEffect = std::variant<LowPass, HighPass, Delay, Reverb>;

struct AudioSettings {
    uint32_t sampleRate = 0;   // 0 = celui du périphérique
    uint32_t channels = 0;
    bool noDevice = false;     // tests : pas de sortie, le mixage se lit avec readFrames
};

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    // false sans carte son : le moteur reste muet et chaque appel ne fait rien
    bool init(const AudioSettings& settings = {});
    void shutdown();
    bool initialized() const;
    // recycle les sons terminés, une fois par frame
    void update();

    BusHandle master() const { return {}; }
    BusHandle createBus(const std::string& name, BusHandle parent = {});
    std::optional<BusHandle> findBus(const std::string& name) const;
    void setBusVolume(BusHandle bus, float volume);
    float busVolume(BusHandle bus) const;
    // fige les sons du bus là où ils en sont (menu pause)
    void setBusPaused(BusHandle bus, bool paused);
    void setBusEffects(BusHandle bus, std::span<const AudioEffect> effects);
    // change les réglages d'un effet déjà en place sans couper le son, false si l'index n'a pas ce type
    // le temps d'un Delay reste celui de setBusEffects
    bool setBusEffect(BusHandle bus, std::size_t index, const AudioEffect& effect);

    // garde le fichier décodé en mémoire, play le fait tout seul pour les sons non streamés
    bool preload(const std::string& path);
    void unload(const std::string& path);
    void unloadAll();

    SoundHandle play(const std::string& path, const PlayParams& params = {});
    void stop(SoundHandle sound, float fadeOut = 0.f);
    void stopAll();
    void setPaused(SoundHandle sound, bool paused);
    bool exists(SoundHandle sound) const;
    bool isPlaying(SoundHandle sound) const;
    void setVolume(SoundHandle sound, float volume);
    float volume(SoundHandle sound) const;
    void setPitch(SoundHandle sound, float pitch);
    void setPan(SoundHandle sound, float pan);
    void setPosition(SoundHandle sound, glm::vec3 position, glm::vec3 velocity = glm::vec3(0.f));
    std::size_t activeSounds() const;

    // repère openal : -z devant, +y en haut
    void setListener(glm::vec3 position, glm::vec3 forward = { 0.f, 0.f, -1.f }, glm::vec3 up = { 0.f, 1.f, 0.f }, glm::vec3 velocity = glm::vec3(0.f));

    uint32_t sampleRate() const;
    uint32_t channels() const;
    // sans périphérique : mixe frameCount frames entrelacées dans out, renvoie le nombre lu
    std::size_t readFrames(float* out, std::size_t frameCount);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
