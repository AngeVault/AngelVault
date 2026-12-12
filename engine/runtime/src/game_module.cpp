#include "game_module.h"
#include "ecs/behavior_factory.h"
#include "ecs/game_components.h"
#include "ecs/game_module_tag.h"
#include "game_systems.h"
#include "scene/component_serializer.h"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dlfcn.h>
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {
fs::path toPath(const std::string& utf8) { return fs::path(std::u8string(utf8.begin(), utf8.end())); }
std::string fromPath(const fs::path& p) {
    const std::u8string s = p.generic_u8string();
    return std::string(s.begin(), s.end());
}
void setError(std::string* error, const std::string& message) { if (error) *error = message; }

using ApiFn = int (*)();

// un seul module par session : deux projets mélangeraient leurs registres
std::string loadedPath;
void* loadedLib = nullptr;
fs::path loadedFile;   // la copie chargée
int loadCount = 0;     // nom de copie différent à chaque rechargement

#ifdef _WIN32
void* openLibrary(const fs::path& p, std::string& err) {
    HMODULE lib = LoadLibraryW(p.c_str());
    if (!lib) err = "LoadLibrary a échoué (code " + std::to_string(GetLastError()) + ")";
    return lib;
}
void* findSymbol(void* lib, const char* name) { return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(lib), name)); }
void closeLibrary(void* lib) { FreeLibrary(static_cast<HMODULE>(lib)); }
unsigned long processId() { return GetCurrentProcessId(); }
// dossier de AngeVault.dll : celle qui contient ce code
fs::path engineDir() {
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&GameModule::loaded), &self)) return {};
    wchar_t buffer[MAX_PATH];
    const DWORD n = GetModuleFileNameW(self, buffer, MAX_PATH);
    return n ? fs::path(std::wstring(buffer, n)).parent_path() : fs::path();
}
#else
void* openLibrary(const fs::path& p, std::string& err) {
    void* lib = dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) err = dlerror();
    return lib;
}
void* findSymbol(void* lib, const char* name) { return dlsym(lib, name); }
void closeLibrary(void* lib) { dlclose(lib); }
unsigned long processId() { return static_cast<unsigned long>(getpid()); }
fs::path engineDir() {
    Dl_info info{};
    if (!dladdr(reinterpret_cast<void*>(&GameModule::loaded), &info) || !info.dli_fname) return {};
    return fs::path(info.dli_fname).parent_path();
}
#endif

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string();
}

// on charge une copie : l'original reste libre pour le linker (une dll chargée est verrouillée sous windows)
// nom différent à chaque fois : dlopen rendrait l'ancienne si elle n'était pas vraiment déchargée
fs::path loadedCopy(const fs::path& original, std::string& err) {
    const fs::path dir = original.parent_path() / "loaded";
    std::error_code ec;
    fs::create_directories(dir, ec);
    // copies des sessions fermées, celles encore ouvertes refusent de partir sous windows
    std::vector<fs::path> old;
    for (const auto& entry : fs::directory_iterator(dir, ec)) old.push_back(entry.path());
    for (const fs::path& p : old) fs::remove(p, ec);
    const std::string name = original.stem().string() + "-" + std::to_string(processId()) + "-" + std::to_string(++loadCount);
    const fs::path copy = dir / (name + original.extension().string());
    if (!fs::copy_file(original, copy, fs::copy_options::overwrite_existing, ec)) { err = "copie impossible vers " + fromPath(copy) + " : " + ec.message(); return {}; }
    return copy;
}

// retire du moteur tout ce qui pointe dans le code du module, puis le décharge
void unloadCurrent() {
    BehaviorFactory::get().removeModule();
    GameSystemRegistry::get().removeModule();
    GameComponentRegistry::get().removeModule();
    SerializerRegistry::get();   // se resynchronise : ses copies des composants de jeu partent avant le code
    closeLibrary(loadedLib);
    std::error_code ec;
    fs::remove(loadedFile, ec);
    loadedLib = nullptr;
    loadedFile.clear();
    loadedPath.clear();
}
} // namespace

namespace GameModule {

std::string path(const std::string& projectDir) {
#ifdef _WIN32
    return fromPath(toPath(projectDir) / ".build" / "game.dll");
#else
    return fromPath(toPath(projectDir) / ".build" / "game.so");
#endif
}

bool required(const std::string& projectDir) {
    std::error_code ec;
    return fs::exists(toPath(projectDir) / "CMakeLists.txt", ec);
}

bool upToDate(const std::string& projectDir) {
    const std::string engine = readFile(engineDir() / "AngeVault.id");
    if (engine.empty()) return true;   // moteur sans empreinte (build à la main) : rien à comparer
    return readFile(toPath(path(projectDir)).replace_extension(".id")) == engine;
}

bool load(const std::string& projectDir, std::string* error) {
    if (!required(projectDir)) return true;
    const std::string file = path(projectDir);
    std::error_code ec;
    const fs::path p = fs::weakly_canonical(toPath(file), ec);
    const std::string key = fromPath(p);
    if (key == loadedPath) return true;
    if (!loadedPath.empty()) { setError(error, "un autre module est déjà chargé (" + loadedPath + ") : relancer pour changer de projet"); return false; }
    if (!fs::exists(p, ec)) { setError(error, "module introuvable : " + file + " (compiler le code du projet)"); return false; }
    // ses REGISTER_* tournent dès le chargement, avant tout test : un module d'un autre moteur planterait là
    if (!upToDate(projectDir)) { setError(error, "module compilé pour une autre version du moteur : " + file + " (recompiler)"); return false; }

    std::string err;
    const fs::path copy = loadedCopy(p, err);
    if (copy.empty()) { setError(error, "module illisible : " + file + " : " + err); return false; }
    GameModuleTag::setLoading(true);   // ses REGISTER_* tournent pendant le chargement
    void* lib = openLibrary(copy, err);
    GameModuleTag::setLoading(false);
    if (!lib) { setError(error, "module illisible : " + file + " : " + err); return false; }
    loadedLib = lib;
    loadedFile = copy;
    loadedPath = key;
    auto api = reinterpret_cast<ApiFn>(findSymbol(lib, "avGameModuleApi"));
    if (!api) { setError(error, "pas un module AngeVault : " + file); unloadCurrent(); return false; }
    if (api() != AV_GAME_MODULE_API) { setError(error, "module d'une autre version du moteur : recompiler le projet"); unloadCurrent(); return false; }
    return true;
}

bool reload(const std::string& projectDir, std::string* error) {
    if (loadedLib) {
        std::error_code ec;
        if (fromPath(fs::weakly_canonical(toPath(path(projectDir)), ec)) != loadedPath) { setError(error, "un autre projet est chargé : relancer pour changer de projet"); return false; }
        unloadCurrent();
    }
    return load(projectDir, error);
}

bool loaded() { return loadedLib != nullptr; }

}
