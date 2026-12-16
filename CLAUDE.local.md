# AngeVault

moteur de jeu 2d complet et modulable inspiré de unity : un module par sous-système dans `engine/`, éditeur Qt dans `editor/`, jeux dans `projects/`
C++20, CMake + Ninja, SFML 3.1, glm, nlohmann_json, Qt 6 pour l'éditeur

- `engine/` : core (ecs, math), render2d, tilemap, scene, physics2d, input, particles, ai, ui, runtime
- `editor/` : éditeur Qt (panels, hierarchy, inspector, outils tileset)
- `projects/` : sandbox, rpg, test (`.angproj` + scènes)
- `tests/` : tests du moteur
- `legacy/` : ancien code rts, ne pas modifier
- build linux : preset `dev` (`cmake --preset dev && cmake --build out/build/dev`)

pense moteur générique avant tout : ce qui est propre à un jeu va dans `projects/`, pas dans `engine/`

## consigne

consigne complète : `docs/Projet de deuxième année — éditeur RPG.pdf`
à la base un éditeur de maps rpg + une démo jouable faite avec, on vise plus large (moteur complet) mais la consigne reste le minimum à tenir

- jalons : alpha 04/11/2026, bêta 25/11/2026, gold 16/12/2026 (stabilisation seulement, aucune grosse feature)
- priorité : le socle indispensable passe avant les features avancées et les extensions
- données séparées du code : une map, un pnj, un coffre ou un ennemi se configure dans l'éditeur, jamais en codant chaque instance
- mêmes données dans l'éditeur et le jeu, mode test lancé depuis l'éditeur avec retour à l'éditeur
- pas de dépendance inutile entre éditeur et moteur

socle indispensable
- éditeur : création de map, grille, palette, placer/remplacer/sélectionner/supprimer des tiles, vue avec zoom et déplacement, 3 layers (fond, principal, supérieur) avec layer actif visible, collisions, sauvegarde/chargement
- objets : pnj, ennemis, coffres, ramassage d'objets, interactions, transitions entre maps
- jeu : déplacement avec collisions, dialogues, une quête acceptable et accomplie, un ennemi combattable, une récompense ou un événement de progression
- démo : début d'histoire, une map extérieure et une intérieure ou un donjon, plusieurs pnj, ennemis et objets, progression jusqu'à un objectif intermédiaire

features avancées
- autotiling
- tiles animées, objets à plusieurs états visuels, effets visuels
- transparence du décor quand le joueur passe derrière, configurable dans l'éditeur
- cycle jour-nuit par shader, pnj/ennemis/événements selon l'heure
- steering (wander, seek, flee, arrive, pursuit, obstacle avoidance) configurable dans l'éditeur et compatible avec les collisions
- ergonomie : undo/redo, panneaux escamotables, raccourcis, propriétés contextuelles

livrables en plus du code : doc technique (architecture, format de sauvegarde, features) et bilan du projet

## git / github

- ne touche pas à git ni à github : pas de commit, push, branche, merge, rebase, stash, PR
- à la fin d'une tâche, donne dans le chat le message de commit prêt à copier, en suivant `docs/commits.md` (gitmoji, type, scope, résumé en minuscule sans point)

## code et commentaires

- pas de tabulations ou d'indentation d'alignement inutiles
- pas de retours à la ligne inutiles, notamment dans les paramètres de fonction : une signature ou un appel tient sur une ligne
- commentaires courts et humains, en minuscule et sans point final
- pas de pavé de commentaires : une ligne qui dit le pourquoi, pas le quoi

```cpp
// place le joueur sur le point d'arrivée
SceneChangeResult changeScene(Registry& registry, const std::string& projectDir, const std::string& scenePath, const std::string& spawnName);
```

## éditeur, rendu et réponses

- aucun texte dans l'éditeur : pas de labels, de phrases d'aide ni de messages explicatifs
- seule exception : les tooltips au survol, un ou deux mots max (ex : `gomme`, `remplir`, `layer fond`)
- l'éditeur doit être intuitif : icônes, couleurs, aperçus, surbrillance au survol, drag and drop, retour visuel immédiat
- si une action n'est pas compréhensible sans texte, revoir l'ergonomie au lieu d'ajouter du texte
- réponses dans le chat concises : ce qui a changé, où, et le commit, sans blabla
