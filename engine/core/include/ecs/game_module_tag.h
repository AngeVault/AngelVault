#pragma once
// vrai pendant le chargement du module du jeu (GameModule) : les REGISTER_* qui tournent alors
// sont marqués, et retirés des registres avant de décharger le module (hot reload)
namespace GameModuleTag {
bool loading();
void setLoading(bool loading);
}
