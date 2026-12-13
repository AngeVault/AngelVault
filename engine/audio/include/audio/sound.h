#pragma once
// sons depuis n'importe quel système ou script, ids de assets/sounds.json :
//     sound::play("hit");
//     sound::play("explosion", { pos.x, pos.y, 0.f });
//     sound::playMusic("village");
// sans Game (tests), rien ne joue
#include "audio/sound_manager.h"

namespace sound {

inline SoundHandle play(const std::string& id) {
    SoundManager* m = SoundManager::current(); return m ? m->play(id) : SoundHandle{};
}
inline SoundHandle play(const std::string& id, glm::vec3 position) {
    SoundManager* m = SoundManager::current(); return m ? m->play(id, position) : SoundHandle{};
}
inline void stop(SoundHandle sound, float fadeOut = 0.f) {
    if (SoundManager* m = SoundManager::current()) m->stop(sound, fadeOut);
}
inline void setPosition(SoundHandle sound, glm::vec3 position) {
    if (SoundManager* m = SoundManager::current()) m->setPosition(sound, position);
}
inline void playMusic(const std::string& id, float fade = 1.f) {
    if (SoundManager* m = SoundManager::current()) m->playMusic(id, fade);
}
inline void stopMusic(float fade = 1.f) {
    if (SoundManager* m = SoundManager::current()) m->stopMusic(fade);
}
inline void setVolume(const std::string& bus, float volume) {
    if (SoundManager* m = SoundManager::current()) m->setBusVolume(bus, volume);
}
inline float volume(const std::string& bus) {
    const SoundManager* m = SoundManager::current(); return m ? m->busVolume(bus) : 0.f;
}

}
