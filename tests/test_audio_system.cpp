#include "components/audio_listener.h"
#include "components/audio_source.h"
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

void writeSine(const std::filesystem::path& path, uint32_t frames) {
    const uint32_t rate = 48000;
    std::vector<int16_t> samples(frames);
    for (uint32_t i = 0; i < frames; ++i) samples[i] = static_cast<int16_t>(std::sin(i * 440.0 * 6.283185 / rate) * 16000);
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
    std::filesystem::remove_all(dir);
    if (g_failures == 0) std::printf("test_audio_system : OK\n");
    return g_failures == 0 ? 0 : 1;
}
