#pragma once
#include "audio/audio_engine.h"

#include <map>
#include <string>
#include <vector>

struct FloatRange {
    float min = 1.f;
    float max = 1.f;
};

// un id de la banque : le code dit « hit », l'éditeur règle le reste
struct SoundDef {
    std::vector<std::string> files;   // tiré au hasard à chaque lecture
    std::string bus;                  // vide = master
    FloatRange volume;
    FloatRange pitch;
    bool loop = false;
    bool stream = false;
    int maxInstances = 0;             // 0 = sans limite, au-delà le plus ancien est coupé
    float cooldown = 0.f;             // secondes entre deux lectures
    SpatialParams spatial{ .enabled = true };   // utilisé par play(id, position)
};

struct BusDef {
    std::string name;
    std::string parent;   // vide = master
    float volume = 1.f;
};

// assets/sounds.json du projet
struct SoundBank {
    float unitsPerMeter = 1.f;   // 2d : pixels par mètre
    bool flipY = false;          // 2d : y vers le bas
    std::vector<BusDef> buses;   // un parent avant ses enfants
    std::map<std::string, SoundDef> sounds;

    bool loadFromFile(const std::string& path, std::string* error = nullptr);
    bool loadFromString(const std::string& text, std::string* error = nullptr);
    bool saveToFile(const std::string& path) const;
    std::string toString() const;
};
