# AngeVault : bêta

Moteur de jeu 2D avec son éditeur. Tu écris tes composants, comportements et systèmes en C++, l'éditeur les compile et les affiche.

## Contenu

- `bin/AngeVaultEditor` : l'éditeur
- `bin/AngeVaultPlayer` : lance un projet hors de l'éditeur (`AngeVaultPlayer projet.angproj`)
- `projects/rpg` : projet d'exemple
- `include/`, `lib/` : le SDK utilisé pour compiler ton code
- `tools/` (Windows) : le compilateur, cmake et ninja, rien à installer

## Prérequis

- **Windows** : rien.
- **Linux** : `g++`, `cmake` (3.28 ou plus) et `ninja`, plus `libxcb-cursor`.
  - Fedora : `sudo dnf install gcc-c++ cmake ninja-build xcb-util-cursor`
  - Ubuntu : `sudo apt install g++ cmake ninja-build libxcb-cursor0`
  - Si l'éditeur refuse de démarrer avec une erreur `GLIBCXX`, ta distribution est trop ancienne pour cette version.

## Démarrer

1. Lance l'éditeur. Il ouvre le projet d'exemple.
2. La première fois, les composants du jeu apparaissent en gris : le code n'est pas encore compilé. Fais **Exécuter > Compiler** (Ctrl+B). L'éditeur compile puis recharge le code, sans redémarrer.
3. **F5** pour jouer dans l'éditeur, **Ctrl+F5** pour lancer le jeu dans sa propre fenêtre.

## Ton projet

1. **Fichier > Nouveau projet**, puis choisis un dossier.
2. Ouvre ce dossier dans VS Code, avec les extensions **C/C++** et **CMake Tools**, ou dans CLion. L'autocomplétion du moteur marche directement.
3. Écris ton code :
   - `components/` : données (`REGISTER_COMPONENT`)
   - `behaviors/` : scripts posés sur une entité (`REGISTER_BEHAVIOR`), un exemple est fourni
   - `systems/` : logique sur toutes les entités (`REGISTER_SYSTEM`)
4. Dans l'éditeur : **Ctrl+B**. Le code est rechargé, la scène et l'historique (Ctrl+Z) sont gardés. En cas d'erreur, elle s'affiche dans la Console et rien ne change.

Tes scènes ne perdent jamais un composant dont le code ne compile plus : il reste grisé jusqu'à la prochaine compilation réussie.

## Signaler un problème

Joins le texte de la Console de l'éditeur, et si possible le projet.
