// généré par cmake (av_game_module) : ne pas modifier
#include "rpg_game_code.h"

#ifdef _WIN32
#define AV_EXPORT extern "C" __declspec(dllexport)
#else
#define AV_EXPORT extern "C"
#endif

// version du contrat éditeur / module : l'éditeur refuse un module d'une autre version
AV_EXPORT int avGameModuleApi() { return 1; }
