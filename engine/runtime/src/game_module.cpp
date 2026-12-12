#include "game_module.h"

#include <filesystem>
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

#ifdef _WIN32
void* openLibrary(const fs::path& p, std::string& err) {
    HMODULE lib = LoadLibraryW(p.c_str());
    if (!lib) err = "LoadLibrary a échoué (code " + std::to_string(GetLastError()) + ")";
    return lib;
}
void* findSymbol(void* lib, const char* name) { return reinterpret_cast<void*>(GetProcAddress(static_cast<HMODULE>(lib), name)); }
unsigned long processId() { return GetCurrentProcessId(); }
#else
void* openLibrary(const fs::path& p, std::string& err) {
    void* lib = dlopen(p.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!lib) err = dlerror();
    return lib;
}
void* findSymbol(void* lib, const char* name) { return dlsym(lib, name); }
unsigned long processId() { return static_cast<unsigned long>(getpid()); }
#endif

// on charge une copie : l'original reste libre pour le linker (une dll chargée est verrouillée sous windows)
fs::path loadedCopy(const fs::path& original, std::string& err) {
    const fs::path dir = original.parent_path() / "loaded";
    std::error_code ec;
    fs::create_directories(dir, ec);
    // copies des sessions fermées, celles encore ouvertes refusent de partir sous windows
    std::vector<fs::path> old;
    for (const auto& entry : fs::directory_iterator(dir, ec)) old.push_back(entry.path());
    for (const fs::path& p : old) fs::remove(p, ec);
    const fs::path copy = dir / (original.stem().string() + "-" + std::to_string(processId()) + original.extension().string());
    if (!fs::copy_file(original, copy, fs::copy_options::overwrite_existing, ec)) { err = "copie impossible vers " + fromPath(copy) + " : " + ec.message(); return {}; }
    return copy;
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

bool load(const std::string& projectDir, std::string* error) {
    if (!required(projectDir)) return true;
    const std::string file = path(projectDir);
    std::error_code ec;
    const fs::path p = fs::weakly_canonical(toPath(file), ec);
    const std::string key = fromPath(p);
    if (key == loadedPath) return true;
    if (!loadedPath.empty()) { setError(error, "un autre module est déjà chargé (" + loadedPath + ") : relancer pour changer de projet"); return false; }
    if (!fs::exists(p, ec)) { setError(error, "module introuvable : " + file + " (compiler le code du projet)"); return false; }

    std::string err;
    const fs::path copy = loadedCopy(p, err);
    if (copy.empty()) { setError(error, "module illisible : " + file + " : " + err); return false; }
    void* lib = openLibrary(copy, err);
    if (!lib) { setError(error, "module illisible : " + file + " : " + err); return false; }
    // jamais déchargé, même refusé : ses REGISTER_* ont déjà rempli les registres au chargement
    auto api = reinterpret_cast<ApiFn>(findSymbol(lib, "avGameModuleApi"));
    if (!api) { setError(error, "pas un module AngeVault : " + file); return false; }
    if (api() != AV_GAME_MODULE_API) { setError(error, "module d'une autre version du moteur : recompiler le projet"); return false; }
    loadedPath = key;
    return true;
}

}
