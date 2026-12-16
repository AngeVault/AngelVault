#include "ecs/game_module_tag.h"

namespace {
bool g_loading = false;
}

bool GameModuleTag::loading() { return g_loading; }
void GameModuleTag::setLoading(bool loading) { g_loading = loading; }
