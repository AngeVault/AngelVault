#include "components/audio_listener.h"
#include "components/audio_source.h"
#include "components/audio_zone.h"
#include "components/transform2d.h"
#include "ecs/registry.h"
#include "systems/audio_system.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_failures; } } while (0)

namespace {

void writeSine(const std::filesystem::path& path, uint32_t frames, double freq = 440.0) {
    const uint32_t rate = 48000;
    std::vector<int16_t> samples(frames);
    for (uint32_t i = 0; i < frames; ++i) samples[i] = static_cast<int16_t>(std::sin(i * freq * 6.283185 / rate) * 16000);
    const uint32_t dataSize = frames * 2;
    auto u32 = [](std::ofstream& f, uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
    auto u16 = [](std::ofstream& f, uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
    std::ofstream f(path, std::ios::binary);
    f.write("RIFF", 4); u32(f, 36 + dataSize); f.write("WAVE", 4);
    f.write("fmt ", 4); u32(f, 16); u16(f, 1); u16(f, 1); u32(f, rate); u32(f, rate * 2); u16(f, 2); u16(f, 16);
    f.write("data", 4); u32(f, dataSize);
    f.write(reinterpret_cast<const char*>(samples.data()), dataSize);
}

float peak(AudioEngine& audio, std::size_t frames) {
    std::vector<float> buffer(frames * audio.channels());
    audio.readFrames(buffer.data(), frames);
    float p = 0.f;
    for (float v : buffer) p = std::max(p, std::abs(v));
    return p;
}

Entity source(Registry& r, sf::Vector2f pos, bool playOnStart, bool spatial = true) {
    Entity e = r.createEntity();
    r.addComponent<Transform2D>(e).setPosition(pos);
    AudioSource& s = r.addComponent<AudioSource>(e);
    s.sound = "torch";
    s.playOnStart = playOnStart;
    s.spatial = spatial;
    return e;
}

}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / "angevault_test_audio_system";
    std::filesystem::create_directories(dir);
    writeSine(dir / "torch.wav", 4800);

    AudioEngine audio;
    CHECK(audio.init({ .noDevice = true }));
    SoundManager sounds(audio);
    SoundBank bank;
    bank.loadFromString(R"({ "sounds": { "torch": { "file": "torch.wav", "loop": true, "spatial": { "attenuation": "linear", "minDistance": 10, "maxDistance": 100 } } } })");
    sounds.setBank(bank, dir.string());

    glm::vec3 camera{ 0.f };
    AudioSystem system(sounds, [&] { return camera; });
    Registry r;

    // au démarrage : lancé à la première mise à jour, entendu près de la caméra
    Entity torch = source(r, { 5.f, 0.f }, true);
    system.onUpdate(r, 0.016f);
    CHECK(r.getComponent<AudioSource>(torch).isPlaying());
    CHECK(peak(audio, 1024) > 0.05f);

    // la caméra s'éloigne : plus rien
    camera = { 1000.f, 0.f, 0.f };
    system.onUpdate(r, 0.016f);
    peak(audio, 1024);
    CHECK(peak(audio, 1024) < 1e-3f);

    // un AudioListener l'emporte sur la caméra
    Entity player = r.createEntity();
    r.addComponent<Transform2D>(player).setPosition({ 0.f, 0.f });
    r.addComponent<AudioListener>(player);
    system.onUpdate(r, 0.016f);
    peak(audio, 1024);
    CHECK(peak(audio, 1024) > 0.05f);

    // volume du composant appliqué en jeu
    r.getComponent<AudioSource>(torch).volume = 0.f;
    system.onUpdate(r, 0.016f);
    peak(audio, 1024);
    CHECK(peak(audio, 1024) < 1e-3f);
    r.getComponent<AudioSource>(torch).volume = 1.f;

    // entité détruite : son son s'arrête avec elle
    r.destroyEntity(torch);
    r.flushPendingDestroys();
    system.onUpdate(r, 0.016f);
    sounds.update(0.1f);
    peak(audio, 4800);
    sounds.update(0.1f);
    CHECK(audio.activeSounds() == 0);

    // sans playOnStart : attend play() puis s'arrête sur stop()
    Entity door = source(r, { 0.f, 0.f }, false, false);
    system.onUpdate(r, 0.016f);
    CHECK(!r.getComponent<AudioSource>(door).isPlaying() && audio.activeSounds() == 0);
    r.getComponent<AudioSource>(door).play();
    system.onUpdate(r, 0.016f);
    CHECK(r.getComponent<AudioSource>(door).isPlaying() && audio.activeSounds() == 1);
    r.getComponent<AudioSource>(door).play();
    system.onUpdate(r, 0.016f);
    CHECK(audio.activeSounds() == 1);
    r.getComponent<AudioSource>(door).stop();
    system.onUpdate(r, 0.016f);
    CHECK(!r.getComponent<AudioSource>(door).isPlaying());

    // composant retiré : pareil
    r.getComponent<AudioSource>(door).play();
    system.onUpdate(r, 0.016f);
    r.removeComponent<AudioSource>(door);
    system.onUpdate(r, 0.016f);
    peak(audio, 4800);
    sounds.update(0.1f);
    CHECK(audio.activeSounds() == 0);

    // fin du jeu : tout est coupé
    source(r, { 0.f, 0.f }, true);
    system.onUpdate(r, 0.016f);
    system.onStop(r);
    CHECK(audio.activeSounds() == 0);

    audio.shutdown();

    // AudioZone : réverb et passe-bas du bus sfx selon où est l'écouteur
    {
        writeSine(dir / "click.wav", 2400);
        writeSine(dir / "high.wav", 9600, 6000.0);
        AudioEngine zoneAudio;
        zoneAudio.init({ .noDevice = true });
        SoundManager zoneSounds(zoneAudio);
        SoundBank zoneBank;
        zoneBank.loadFromString(R"({ "buses": [ { "name": "sfx" } ], "sounds": { "click": { "file": "click.wav", "bus": "sfx" }, "high": { "file": "high.wav", "bus": "sfx" } } })");
        zoneSounds.setBank(zoneBank, dir.string());
        glm::vec3 ear{ 1000.f, 0.f, 0.f };
        AudioSystem zoneSystem(zoneSounds, [&] { return ear; });
        Registry zr;
        Entity cave = zr.createEntity();
        zr.addComponent<Transform2D>(cave);
        AudioZone& zone = zr.addComponent<AudioZone>(cave);
        zone.halfSize = { 100.f, 100.f };
        zone.reverb = 1.f;
        zone.roomSize = 0.9f;

        // queue après un clic de 50 ms : ce qui reste quand le son lui-même est fini
        auto tail = [&] {
            zoneSounds.play("click");
            peak(zoneAudio, 2400 + 1200);
            return peak(zoneAudio, 9600);
        };
        zoneSystem.onUpdate(zr, 0.016f);
        const float dry = tail();
        CHECK(dry < 1e-3f);

        // on entre : fondu, à peine de réverb au début, toute la réverb une seconde plus tard
        ear = { 0.f, 0.f, 0.f };
        zoneSystem.onUpdate(zr, 0.016f);
        const float entering = tail();
        for (int i = 0; i < 60; ++i) zoneSystem.onUpdate(zr, 0.016f);
        const float inside = tail();
        CHECK(inside > 0.02f && entering < inside * 0.5f);

        // passe-bas : un son aigu est étouffé
        zone.reverb = 0.f;
        zone.lowPass = 300.f;
        zone.fade = 0.f;
        zoneSystem.onUpdate(zr, 0.016f);
        peak(zoneAudio, 9600);
        zoneSounds.play("high");
        CHECK(peak(zoneAudio, 4800) < 0.05f);
        zoneSounds.stopAll();
        ear = { 1000.f, 0.f, 0.f };
        zoneSystem.onUpdate(zr, 0.016f);
        zoneSounds.play("high");
        CHECK(peak(zoneAudio, 4800) > 0.3f);
        zoneSounds.stopAll();

        // zone détruite : la chaîne est retirée, le son repasse sec
        zone.reverb = 1.f;
        zone.lowPass = 0.f;
        ear = { 0.f, 0.f, 0.f };
        zoneSystem.onUpdate(zr, 0.016f);
        zr.destroyEntity(cave);
        zr.flushPendingDestroys();
        zoneSystem.onUpdate(zr, 0.016f);
        peak(zoneAudio, 48000);
        CHECK(tail() < 1e-3f);
        zoneAudio.shutdown();
    }

    std::filesystem::remove_all(dir);
    if (g_failures == 0) std::printf("test_audio_system : OK\n");
    return g_failures == 0 ? 0 : 1;
}
