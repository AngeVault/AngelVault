#include "audio/audio_engine.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <vector>

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_failures; } } while (0)

namespace {

// sinus mono 16 bits, assez court pour finir pendant le test
void writeSine(const std::string& path, uint32_t rate, uint32_t frames) {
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

}

int main() {
    const std::string wav = (std::filesystem::temp_directory_path() / "angevault_test_audio.wav").string();
    writeSine(wav, 48000, 4800);

    AudioEngine audio;
    CHECK(audio.init({ .noDevice = true }));
    CHECK(audio.channels() == 2 && audio.sampleRate() == 48000);

    // lecture : le mixage n'est plus silencieux
    SoundHandle sound = audio.play(wav);
    CHECK(sound.valid() && audio.exists(sound) && audio.isPlaying(sound));
    CHECK(audio.activeSounds() == 1);
    CHECK(peak(audio, 1024) > 0.1f);

    // son fini : recyclé, l'ancien handle ne vise plus rien
    peak(audio, 8000);
    audio.update();
    CHECK(!audio.exists(sound) && audio.activeSounds() == 0);
    SoundHandle reused = audio.play(wav);
    CHECK(reused.index == sound.index && reused.generation != sound.generation);
    audio.setVolume(sound, 0.f);
    CHECK(audio.isPlaying(reused));
    audio.stop(reused);
    CHECK(!audio.exists(reused));

    // bus : volume et pause
    BusHandle sfx = audio.createBus("sfx");
    CHECK(audio.findBus("sfx") == sfx && audio.createBus("sfx") == sfx && !audio.findBus("inconnu"));
    audio.setBusVolume(sfx, 0.f);
    SoundHandle muted = audio.play(wav, { .bus = sfx });
    CHECK(peak(audio, 1024) < 1e-4f);
    audio.setBusVolume(sfx, 1.f);
    audio.setBusPaused(sfx, true);
    peak(audio, 8000);
    audio.update();
    CHECK(audio.exists(muted));
    audio.setBusPaused(sfx, false);
    CHECK(peak(audio, 1024) > 0.1f);
    audio.stopAll();

    // effets : la chaîne reste branchée sur le master
    const AudioEffect effects[] = { LowPass{ 2000.f }, Delay{ 0.05f, 0.3f } };
    audio.setBusEffects(sfx, effects);
    audio.play(wav, { .bus = sfx });
    CHECK(peak(audio, 1024) > 0.05f);
    audio.setBusEffects(sfx, {});
    CHECK(peak(audio, 1024) > 0.05f);
    audio.stopAll();
    // vide la traîne du resampler et des filtres
    peak(audio, 1024);

    // spatial : loin derrière la distance max, on n'entend presque rien
    PlayParams far;
    far.position = { 500.f, 0.f, 0.f };
    far.spatial = { .enabled = true, .attenuation = Attenuation::Linear, .minDistance = 1.f, .maxDistance = 10.f };
    audio.play(wav, far);
    CHECK(peak(audio, 1024) < 1e-3f);
    audio.stopAll();

    // fichier absent : handle invalide, pas de crash
    CHECK(!audio.play("absent.wav").valid());

    audio.shutdown();
    CHECK(!audio.initialized() && !audio.play(wav).valid());
    std::filesystem::remove(wav);

    if (g_failures == 0) std::printf("test_audio : OK\n");
    return g_failures == 0 ? 0 : 1;
}
