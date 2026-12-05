# Timber : La Revanche du Bûcheron (INFO4006 – Projet SFML)

Version enrichie du jeu Timber (C++17, SFML 3.1).

**Auteur :** Oumar Mohamed Lamine Dicko – NI : A00221609

- `TimberFinal-2026/` : projet Visual Studio (`TimberFinal-2026.sln`), code source, ressources (`graphics/`, `fonts/`, `sound/`) et `highscores.txt`.
- `Rapport/` : rapport technique (`Rapport_Timber.docx`, `.pdf`, source `RAPPORT.md`) et captures d'écran.

## Compiler
Ouvrir `TimberFinal-2026/TimberFinal-2026.sln` dans Visual Studio 2022, configuration **x64** (SFML installé dans `C:\SFML-3.1.0`), puis F5.

Linux (environnement utilisé pour le développement et les tests, SFML 3.1 installé) : `g++ -std=c++17 TimberFinal-2026.cpp -lsfml-graphics -lsfml-window -lsfml-audio -lsfml-system -o timber` (lancer depuis le dossier `TimberFinal-2026`).

## Commandes
Menu : flèches Haut/Bas + Entrée. Jeu : flèches Gauche/Droite, P/Espace = pause, Échap = menu.
