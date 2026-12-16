#pragma once
#include "ecs/reflect.h"
#include <string>

// son porté par une entité (ambiance, torche, musique d'une map), joué par l'AudioSystem
struct AudioSource {
    std::string sound;        // id de assets/sounds.json
    bool playOnStart = true;
    bool spatial = true;      // suit le Transform2D de l'entité, sinon son plat
    float volume = 1.f;       // multiplie celui de la banque, modifiable en jeu

    // depuis un script : traité par l'AudioSystem à sa prochaine mise à jour
    void play() { request = Request::Play; }
    void stop() { request = Request::Stop; }
    bool isPlaying() const { return playing; }

    // état du jeu, jamais sauvegardé
    enum class Request { None, Play, Stop };
    Request request = Request::None;
    bool started = false;
    bool playing = false;
};

template<>
inline ReflectedComponent reflectComponent<AudioSource>(AudioSource& s) {
    return { "AudioSource", {
        { "sound", PropertyInfo::Type::String, &s.sound },
        { "playOnStart", PropertyInfo::Type::Bool, &s.playOnStart },
        { "spatial", PropertyInfo::Type::Bool, &s.spatial },
        { "volume", PropertyInfo::Type::Float, &s.volume },
    } };
}
