#include "systems/audio_system.h"
#include "components/audio_listener.h"
#include "components/transform2d.h"
#include "ecs/registry.h"

namespace {
// coupure courte : pas de clic quand une entité disparaît
constexpr float kStopFade = 0.05f;

glm::vec3 positionOf(Registry& registry, Entity e, float z = 0.f) {
    if (!registry.hasComponent<Transform2D>(e)) return glm::vec3(0.f);
    const sf::Vector2f p = registry.getComponent<Transform2D>(e).getPosition();
    return { p.x, p.y, z };
}
}

AudioSystem::AudioSystem(SoundManager& sounds, std::function<glm::vec3()> fallback) : m_sounds(sounds), m_fallback(std::move(fallback)) {
    priority = 9;   // après le gameplay et la caméra, avant le rendu
}

void AudioSystem::onUpdate(Registry& registry, float dt) {
    updateListener(registry);
    AudioEngine& engine = m_sounds.engine();

    registry.view<AudioSource>([&](Entity e, AudioSource& source) {
        const bool spatial = source.spatial && registry.hasComponent<Transform2D>(e);
        const glm::vec3 position = positionOf(registry, e);
        if (!source.started) {
            source.started = true;
            if (source.playOnStart && source.request == AudioSource::Request::None) source.request = AudioSource::Request::Play;
        }

        auto it = m_tracked.find(e.index);
        // l'index a été réutilisé par une autre entité : l'ancien son n'est plus à elle
        if (it != m_tracked.end() && !(it->second.entity == e)) {
            stop(e.index, kStopFade);
            it = m_tracked.end();
        }

        if (source.request == AudioSource::Request::Stop && it != m_tracked.end()) {
            stop(e.index, kStopFade);
            it = m_tracked.end();
        } else if (source.request == AudioSource::Request::Play) {
            if (it != m_tracked.end()) stop(e.index, 0.f);
            start(e, source, position, spatial);
            it = m_tracked.find(e.index);
        }
        source.request = AudioSource::Request::None;

        if (it == m_tracked.end()) {
            source.playing = false;
            return;
        }
        Tracked& t = it->second;
        if (!engine.exists(t.handle)) {
            m_tracked.erase(it);
            source.playing = false;
            return;
        }
        if (spatial) {
            const glm::vec3 velocity = dt > 0.f ? (position - t.position) / dt : glm::vec3(0.f);
            m_sounds.setPosition(t.handle, position, velocity);
            t.position = position;
        }
        if (t.volume != source.volume) {
            t.volume = source.volume;
            engine.setVolume(t.handle, t.bankVolume * source.volume);
        }
        source.playing = engine.isPlaying(t.handle);
    });

    // entité détruite ou composant retiré : son son s'arrête avec elle
    std::erase_if(m_tracked, [&](const auto& entry) {
        const Entity e = entry.second.entity;
        if (registry.isValid(e) && registry.hasComponent<AudioSource>(e)) return false;
        m_sounds.stop(entry.second.handle, kStopFade);
        return true;
    });
}

void AudioSystem::onStop(Registry&) {
    for (const auto& [index, t] : m_tracked) m_sounds.stop(t.handle, 0.f);
    m_tracked.clear();
}

void AudioSystem::updateListener(Registry& registry) {
    bool found = false;
    glm::vec3 ear{ 0.f };
    registry.view<AudioListener>([&](Entity e, AudioListener& listener) {
        if (found) return;
        found = true;
        ear = positionOf(registry, e, listener.height);
    });
    if (!found && m_fallback) ear = m_fallback();
    m_sounds.setListener(ear);
}

void AudioSystem::start(Entity entity, const AudioSource& source, glm::vec3 position, bool spatial) {
    const SoundHandle handle = spatial ? m_sounds.play(source.sound, position) : m_sounds.play(source.sound);
    if (!handle.valid()) return;
    AudioEngine& engine = m_sounds.engine();
    Tracked t{ entity, handle, engine.volume(handle), source.volume, position };
    engine.setVolume(handle, t.bankVolume * source.volume);
    m_tracked[entity.index] = t;
}

void AudioSystem::stop(uint32_t index, float fade) {
    const auto it = m_tracked.find(index);
    if (it == m_tracked.end()) return;
    m_sounds.stop(it->second.handle, fade);
    m_tracked.erase(it);
}
