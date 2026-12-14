#include "systems/audio_system.h"
#include "components/audio_listener.h"
#include "components/audio_zone.h"
#include "components/transform2d.h"
#include "ecs/registry.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
// coupure courte : pas de clic quand une entité disparaît
constexpr float kStopFade = 0.05f;
// passe-bas grand ouvert : inaudible en 44.1 et 48 khz
constexpr float kOpenCutoff = 20000.f;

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
    updateZones(registry, updateListener(registry), dt);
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
    AudioEngine& engine = m_sounds.engine();
    for (const auto& [name, zb] : m_zoneBuses)
        if (const auto bus = engine.findBus(name)) engine.setBusEffects(*bus, {});
    m_zoneBuses.clear();
}

void AudioSystem::updateZones(Registry& registry, glm::vec3 ear, float dt) {
    AudioEngine& engine = m_sounds.engine();

    // par bus : la zone qui contient l'écouteur, la plus petite gagne, une globale perd toujours
    struct Pick { const AudioZone* zone = nullptr; float area = 0.f; };
    std::unordered_map<std::string, Pick> picks;
    registry.view<AudioZone>([&](Entity e, AudioZone& z) {
        Pick& pick = picks[z.bus];
        float area = std::numeric_limits<float>::max();
        if (!z.global) {
            const glm::vec3 c = positionOf(registry, e);
            if (std::abs(ear.x - c.x) > z.halfSize.x || std::abs(ear.y - c.y) > z.halfSize.y) return;
            area = z.halfSize.x * z.halfSize.y;
        }
        if (!pick.zone || area < pick.area) pick = { &z, area };
    });

    // plus aucune zone sur un bus (changement de scène) : sa chaîne est retirée
    for (auto it = m_zoneBuses.begin(); it != m_zoneBuses.end();) {
        if (picks.contains(it->first)) {
            ++it;
            continue;
        }
        if (const auto bus = engine.findBus(it->first)) engine.setBusEffects(*bus, {});
        it = m_zoneBuses.erase(it);
    }

    for (const auto& [name, pick] : picks) {
        const auto bus = engine.findBus(name);
        if (!bus) continue;
        // hors zone la réverb s'éteint, la taille de la pièce reste pour que la queue ne change pas de forme
        ZoneBus* zb = nullptr;
        const auto found = m_zoneBuses.find(name);
        Acoustics target = found != m_zoneBuses.end() ? found->second.current : Acoustics{};
        target.reverb = 0.f;
        target.cutoff = kOpenCutoff;
        if (pick.zone) {
            const AudioZone& z = *pick.zone;
            target = { std::clamp(z.reverb, 0.f, 1.f), std::clamp(z.roomSize, 0.f, 1.f), std::clamp(z.damping, 0.f, 1.f), z.lowPass > 0.f ? std::clamp(z.lowPass, 20.f, kOpenCutoff) : kOpenCutoff };
        }

        bool force = false;
        if (found == m_zoneBuses.end()) {
            // scène qui commence dans la zone : l'acoustique est là tout de suite, sans fondu
            const AudioEffect chain[] = { LowPass{ kOpenCutoff }, Reverb{ .wet = 0.f } };
            engine.setBusEffects(*bus, chain);
            zb = &m_zoneBuses[name];
            zb->current = target;
            force = true;
        } else {
            zb = &found->second;
        }
        if (pick.zone) zb->fade = pick.zone->fade;

        // fondu exponentiel : 99 % du chemin en `fade` secondes, la coupure en échelle log comme l'oreille
        const float k = zb->fade > 0.f ? 1.f - std::exp(-4.6f * dt / zb->fade) : 1.f;
        Acoustics& cur = zb->current;
        cur.reverb += (target.reverb - cur.reverb) * k;
        cur.roomSize += (target.roomSize - cur.roomSize) * k;
        cur.damping += (target.damping - cur.damping) * k;
        cur.cutoff = std::exp(std::log(cur.cutoff) + (std::log(target.cutoff) - std::log(cur.cutoff)) * k);

        const Acoustics& last = zb->applied;
        const bool changed = std::abs(cur.reverb - last.reverb) > 1e-3f || std::abs(cur.roomSize - last.roomSize) > 1e-3f || std::abs(cur.damping - last.damping) > 1e-3f || std::abs(cur.cutoff / last.cutoff - 1.f) > 5e-3f;
        if (!force && !changed) continue;
        engine.setBusEffect(*bus, 0, LowPass{ cur.cutoff });
        engine.setBusEffect(*bus, 1, Reverb{ cur.roomSize, cur.damping, cur.reverb, 1.f });
        zb->applied = cur;
    }
}

glm::vec3 AudioSystem::updateListener(Registry& registry) {
    bool found = false;
    glm::vec3 ear{ 0.f };
    registry.view<AudioListener>([&](Entity e, AudioListener& listener) {
        if (found) return;
        found = true;
        ear = positionOf(registry, e, listener.height);
    });
    if (!found && m_fallback) ear = m_fallback();
    m_sounds.setListener(ear);
    return ear;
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
