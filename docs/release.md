# faire une release bêta

Une archive par système : éditeur, player, SDK, projet d'exemple, et sous Windows la chaîne de compilation. Le guide des testeurs, livré dans l'archive, est [docs/beta/LISEZMOI.md](beta/LISEZMOI.md).

## Linux

```
cmake --preset release
cmake --build out/build/release
cpack --config out/build/release/CPackConfig.cmake -B out/package
```

Sortie : `out/package/AngeVault-<version>-Linux.tar.gz`.

L'archive fonctionne sur une distribution au moins aussi récente que celle qui l'a compilée (glibc et libstdc++). Pour toucher plus de testeurs, compile-la sur une distribution plus ancienne.

## Windows (MinGW)

Prérequis : Qt avec le kit `mingw_64`, et les outils `Tools/mingw*_64`, `Tools/CMake_64` et `Tools/Ninja` de l'installateur Qt. Les trois doivent être dans le PATH.

```
cmake --preset mingw-release
cmake --build out/build/mingw-release
cpack --config out/build/mingw-release/CPackConfig.cmake -B out/package
```

Sortie : `out/package/AngeVault-<version>-Windows.zip`.

Le MinGW, le cmake et le ninja qui ont compilé le moteur sont copiés dans `tools/`. Le testeur compile donc son code avec la même chaîne que le moteur, ce qu'exige l'ABI C++.

## Avant d'envoyer

1. Extrais l'archive ailleurs que dans le dépôt, puis lance `bin/AngeVaultEditor`.
2. Le projet d'exemple s'ouvre, avec ses composants grisés. Ctrl+B : l'éditeur compile puis recharge le code, et les composants sont actifs.
3. F5 et Ctrl+F5 lancent le jeu.
4. Fichier > Nouveau projet, puis Ctrl+B : ça compile, et le dossier s'ouvre dans VS Code avec l'autocomplétion.

## Composants d'install

- `sdk` : `lib/`, `include/`, `lib/cmake/AngeVault` ([cmake/AngeVaultSdk.cmake](../cmake/AngeVaultSdk.cmake))
- `editor` : `bin/` (éditeur, player, Qt, assets, shaders), `plugins/`, `projects/rpg`, `tools/` sous Windows

Seuls ces deux composants vont dans l'archive. Ce que les dépendances installent elles-mêmes (qtads…) est laissé de côté.
