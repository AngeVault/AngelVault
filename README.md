# AngeVault

**AngeVault** est un moteur de jeu 2D en C++20 accompagné d'un éditeur visuel. Il réunit la création de scènes et de tilemaps, un moteur de jeu modulaire et un mode de test intégré. Les projets et les scènes sont enregistrés dans des fichiers JSON éditables.

> Projet en développement. L'éditeur, le moteur et plusieurs systèmes de jeu évoluent encore.

## Fonctionnalités

### Éditeur

- Édition de scènes avec hiérarchie d'entités et inspecteur de composants.
- Création de tilemaps avec layers, import de tilesets, pinceaux, remplissage, pipette, undo/redo et collisions.
- Gestion de composants et systèmes du jeu, y compris ceux déclarés dans le code C++ du projet.
- Mode de test dans l'éditeur et lancement du jeu dans une fenêtre indépendante.
- Panneaux réorganisables et plusieurs thèmes intégrés. Les thèmes QSS personnalisés peuvent être chargés depuis le menu **Thème**.

### Moteur

- Architecture ECS (entités, composants et systèmes) conçue pour être étendue avec du code C++.
- Rendu 2D, caméra, animations de sprites et tilemaps.
- Physique et collisions 2D, entrées configurables, particules et audio.
- Scènes, prefabs, transitions, gameplay, UI et boucle d'exécution.
- Modules séparés pour isoler les sous-systèmes et permettre leur réutilisation.

### Projet d'exemple

Le dépôt contient un projet RPG (`projects/rpg`) ainsi qu'un projet sandbox. Le projet RPG regroupe des scènes, maps, prefabs, dialogues, assets et du code de jeu (composants, comportements et systèmes).

## Aperçu



![Aperçu général de l'éditeur](docs/media/editor-overview.gif)
![Changement entre les thèmes de l'éditeur](docs/media/editor-themes.gif)
![Création d'une map : tileset, layers et peinture](docs/media/tilemap-editing.gif)
![Modifier une scène puis la tester dans l'éditeur](docs/media/playtest-workflow.gif)
![Exploration et gameplay du projet RPG](docs/media/rpg-gameplay.gif)
()

## Prérequis

- CMake **3.28 ou plus récent**
- Compilateur C++20 (MSVC, GCC ou Clang)
- Ninja
- **Qt 6 Widgets** pour construire l'éditeur

Les dépendances C++ (dont SFML, GLM, nlohmann/json et miniaudio) sont récupérées par CMake lors de la configuration ; une connexion Internet est donc nécessaire à la première configuration. Qt n'est pas téléchargé automatiquement : installe un kit Qt 6 adapté à ton compilateur.

Sur Linux et macOS, le preset `dev` utilise `QT_ROOT` pour localiser Qt si nécessaire. Exemple :

```sh
export QT_ROOT="$HOME/Qt/6.x.y/gcc_64" # Linux ; adapte le chemin et le kit à ta plateforme
```

## Construire et tester

Depuis la racine du dépôt :

```sh
cmake --preset dev
cmake --build out/build/dev
ctest --test-dir out/build/dev --output-on-failure
```

L'exécutable de l'éditeur se trouve dans `out/build/dev/bin/AngeVaultEditor`. Si Qt 6 n'est pas trouvé, CMake peut tout de même construire le moteur et les autres cibles, mais pas l'éditeur.

Pour construire sans l'éditeur :

```sh
cmake --preset dev -DAV_BUILD_EDITOR=OFF
cmake --build out/build/dev
```

Sous Windows, le preset `x64-debug` utilise MSVC et nécessite un environnement de développement Visual Studio. Le preset `mingw-debug` est disponible pour un kit Qt MinGW correspondant au compilateur.

## Lancer le projet RPG

Depuis la racine du dépôt :

```sh
./out/build/dev/bin/AngeVaultEditor
```

Ouvre `projects/rpg/rpg.angproj` dans l'éditeur si le projet n'est pas déjà sélectionné. **Ctrl+B** compile et recharge le code du projet ; **F5** lance le mode de test dans l'éditeur et **Ctrl+F5** lance le jeu dans une fenêtre séparée.

Le jeu peut aussi être lancé directement :

```sh
./out/build/dev/bin/AngeVaultPlayer projects/rpg/rpg.angproj
```

Le player charge la scène de démarrage définie dans le fichier `.angproj`. Une scène précise peut être passée en second argument.

## Créer un projet de jeu

Dans l'éditeur, utilise **Fichier > Nouveau projet** pour créer un projet. Le code du jeu est écrit en C++ et organisé autour de trois types d'extensions :

- `components/` : données attachées aux entités.
- `behaviors/` : comportements individuels attachés aux entités.
- `systems/` : logique appliquée aux entités qui possèdent les composants requis.

Le projet peut être compilé depuis l'éditeur avec **Exécuter > Compiler** (**Ctrl+B**). Les erreurs apparaissent dans la Console ; après une compilation réussie, le nouveau code est chargé sans redémarrer l'éditeur.

Les scènes (`.scene`), projets (`.angproj`), maps (`.map`), prefabs et autres données du jeu sont stockés avec le projet. Le player peut les lancer sans ouvrir l'éditeur.

## Organisation du dépôt

| Chemin | Contenu |
| --- | --- |
| `editor/` | Éditeur Qt et ses ressources (styles, icônes, thèmes) |
| `engine/` | Modules du moteur : ECS, rendu, scènes, physique, gameplay, audio, etc. |
| `player/` | Exécutable pour lancer un projet sans l'éditeur |
| `projects/rpg/` | Projet de démonstration RPG |
| `projects/sandbox/` | Projet minimal de test du moteur |
| `tests/` | Tests automatisés des systèmes du moteur |
| `cmake/` | Configuration CMake, SDK et helpers de modules de jeu |
| `docs/` | Guides de développement et notes du projet |

## Thèmes de l'éditeur

Les thèmes intégrés sont accessibles depuis le menu **Thème** :

- Sombre, Très sombre
- Néon rose, Néon clair
- Sakura clair, Sakura sombre, Sakura chat
- Kindred fleur spirituelle
- Trans, P'tits Malins

Pour utiliser un thème personnalisé, charge un fichier Qt Style Sheet (`.qss`) via **Thème > Charger un fichier QSS...**. **Ctrl+Maj+R** recharge le thème actif.
