#include "audio/sound.h"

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

const char* kBank = R"({
  "unitsPerMeter": 32,
  "flipY": true,
  "buses": [
    { "name": "music", "volume": 0.5 },
    { "name": "sfx" },
    { "name": "steps", "parent": "sfx", "volume": 0.8 }
  ],
  "sounds": {
    "hit": { "files": ["sounds/a.wav", "sounds/b.wav"], "bus": "sfx", "volume": [0.7, 0.9], "pitch": [0.9, 1.1], "maxInstances": 2 },
    "step": { "file": "sounds/a.wav", "bus": "steps", "cooldown": 0.25 },
    "theme": { "file": "sounds/long.wav", "bus": "music", "loop": true, "stream": true },
    "far": { "file": "sounds/a.wav", "spatial": { "attenuation": "linear", "minDistance": 32, "maxDistance": 320 } }
  }
})";

}

int main() {
    // banque : lecture, valeurs par défaut, aller-retour
    {
        SoundBank bank;
        CHECK(bank.loadFromString(kBank));
        CHECK(bank.unitsPerMeter == 32.f && bank.flipY);
        CHECK(bank.buses.size() == 3 && bank.buses[2].parent == "sfx" && bank.buses[1].volume == 1.f);
        const SoundDef& hit = bank.sounds.at("hit");
        CHECK(hit.files.size() == 2 && hit.volume.min == 0.7f && hit.volume.max == 0.9f && hit.maxInstances == 2);
        CHECK(bank.sounds.at("step").files.size() == 1 && bank.sounds.at("step").cooldown == 0.25f);
        CHECK(bank.sounds.at("theme").loop && bank.sounds.at("theme").stream);
        CHECK(bank.sounds.at("far").spatial.attenuation == Attenuation::Linear && bank.sounds.at("far").spatial.maxDistance == 320.f);

        SoundBank copy;
        CHECK(copy.loadFromString(bank.toString()));
        CHECK(copy.toString() == bank.toString());
        CHECK(!copy.loadFromString("pas du json") && copy.sounds.size() == 4);
    }

    // sans Game : la façade ne fait rien
    CHECK(!sound::play("hit").valid());

    const auto dir = std::filesystem::temp_directory_path() / "angevault_test_sound";
    std::filesystem::create_directories(dir / "sounds");
    writeSine(dir / "sounds/a.wav", 4800);
    writeSine(dir / "sounds/b.wav", 4800);
    writeSine(dir / "sounds/long.wav", 48000);

    AudioEngine audio;
    CHECK(audio.init({ .noDevice = true }));
    SoundManager manager(audio);
    SoundManager::setCurrent(&manager);
    SoundBank bank;
    bank.loadFromString(kBank);
    manager.setBank(bank, dir.string());

    // bus créés depuis la banque, réglables par leur nom
    CHECK(audio.findBus("steps").has_value());
    CHECK(std::abs(sound::volume("music") - 0.5f) < 1e-6f);
    sound::setVolume("music", 0.7f);
    CHECK(std::abs(sound::volume("music") - 0.7f) < 1e-6f);

    // id de la banque, fichiers relatifs au projet
    SoundHandle hit = sound::play("hit");
    CHECK(hit.valid() && audio.isPlaying(hit));
    CHECK(peak(audio, 1024) > 0.05f);
    CHECK(!sound::play("inconnu").valid());

    // maxInstances : le plus ancien est coupé
    SoundHandle hit2 = sound::play("hit");
    SoundHandle hit3 = sound::play("hit");
    CHECK(!audio.exists(hit) && audio.exists(hit2) && audio.exists(hit3));
    manager.stopAll();

    // cooldown : pas deux pas dans le même quart de seconde
    CHECK(sound::play("step").valid());
    CHECK(!sound::play("step").valid());
    manager.update(0.3f);
    CHECK(sound::play("step").valid());
    manager.stopAll();
    peak(audio, 1024);

    // spatial en pixels : au-delà de maxDistance on n'entend rien, tout près oui
    manager.setListener({ 0.f, 0.f, 0.f });
    SoundHandle far = sound::play("far", { 1000.f, 0.f, 0.f });
    CHECK(far.valid() && peak(audio, 1024) < 1e-3f);
    sound::setPosition(far, { 10.f, 0.f, 0.f });
    CHECK(peak(audio, 1024) > 0.05f);
    manager.stopAll();
    peak(audio, 1024);

    // musique : une seule à la fois, rejouer la même ne la relance pas
    sound::playMusic("theme", 0.f);
    const std::string current = manager.music();
    CHECK(current == "theme");
    sound::playMusic("theme");
    CHECK(audio.activeSounds() == 1);
    sound::stopMusic(0.f);
    CHECK(manager.music().empty() && audio.activeSounds() == 0);

    SoundManager::setCurrent(nullptr);
    audio.shutdown();
    std::filesystem::remove_all(dir);

    if (g_failures == 0) std::printf("test_sound : OK\n");
    return g_failures == 0 ? 0 : 1;
}
