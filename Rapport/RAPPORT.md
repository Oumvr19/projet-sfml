---
title: "Rapport technique – Timber : La Revanche du Bûcheron"
subtitle: "INFO4006 – Multimédia – Projet final SFML"
author: "Oumar Mohamed Lamine Dicko – NI : A00221609"
date: "Décembre 2026"
---

# 1. Présentation du jeu

*Timber : La Revanche du Bûcheron* est une version enrichie du jeu Timber vu en classe (C++17, SFML 3.1). Le principe reste le même : le bûcheron coupe l'arbre avec les flèches **Gauche/Droite** et doit éviter les branches qui descendent pendant que la barre de temps se vide. La nouvelle version ajoute un menu, trois niveaux de difficulté, un système de vies, des objets à ramasser, une abeille dangereuse, un multiplicateur de combo et un classement des 5 meilleurs scores sauvegardé dans un fichier.

Le jeu s'affiche en plein écran sur toutes les résolutions grâce à une `sf::View` logique de 1920×1080.

![Menu principal](captures/menu.jpg){width=40%} ![Partie en cours](captures/partie.jpg){width=40%}

# 2. Réalisation des quatre exigences

**Exigence 1 – Menu principal.** Au démarrage, l'état `GameState::MainMenu` affiche le titre personnalisé et les options *Jouer*, *Instructions*, *Meilleurs scores* et *Quitter*. Les flèches Haut/Bas (ou W/S) changent l'option et **Entrée** valide. L'option sélectionnée est en jaune, plus grosse et entourée de `> <`. *Jouer* mène au choix de la difficulté, *Quitter* ferme la fenêtre, *Instructions* explique l'objectif et toutes les commandes.

**Exigence 2 – Trois niveaux de difficulté.** Après *Jouer*, le joueur choisit *Facile*, *Normal* ou *Difficile*. Tous les paramètres sont regroupés dans la structure `DifficultySettings`, remplie par la fonction `getDifficultySettings()` (un `switch` sur l'énumération `Difficulty`) :

| Paramètre | Facile | Normal (= jeu de base) | Difficile |
|---|---|---|---|
| Vitesse de l'abeille (px/s) | 100–200 | 200–399 | 450–700 |
| Temps de départ / maximum | 8 s | 6 s | 5 s |
| Vitesse de la barre de temps | ×0,75 | ×1,0 | ×1,35 |
| Probabilité d'une branche | 2/8 | 2/5 | 2/3 |
| Probabilité d'un objet | 30 % | 20 % | 15 % |
| Durée de vie d'un objet | 4 s | 3 s | 2,5 s |
| Pénalité de piqûre | 1 s | 1,5 s | 2 s |

La probabilité des branches est appliquée en passant `branchRandomMax` à `updateBranches()` : le tirage `0..max` donne 0 = gauche, 1 = droite, le reste = aucune branche.

**Exigence 3 – Nouvelle mécanique (voir section 3).** Trois vies + objets à collectionner (points bonus, bonus de temps, vie supplémentaire). L'abeille devient aussi un obstacle.

**Exigence 4 – Pointage amélioré.** Quatre améliorations :

* **Multiplicateur de combo** : chaque coup sans être touché augmente le combo ; le multiplicateur vaut `1 + combo / 10` (max ×5). Une branche ou une piqûre remet le combo à 0. Le combo et le multiplicateur sont affichés sous le score.
* **Points bonus** : une pièce donne `10 × multiplicateur` points.
* **Record personnel** affiché dans le menu et pendant la partie.
* **Classement des 5 meilleurs** dans `highscores.txt` (format `score;difficulté;nom`), relu au lancement par `loadHighScores()`. Si le score entre dans le top 5, le joueur saisit son nom à la fin. L'historique complet des parties (fonction du jeu de base) est conservé dans `scores.txt`.

# 3. Nouvelle mécanique : vies et objets à collectionner

* **Trois vies** (cercles rouges en haut à droite). Une branche du côté du joueur fait perdre une vie (`loseLife()`) : son de mort, texte « -1 vie ! », joueur qui clignote, et la branche est « cassée » pour ne pas toucher deux fois. La partie se termine à 0 vie ou quand le temps est écoulé.
* **Objets** : après un coup de hache, un objet peut apparaître au sol **du côté opposé au joueur**. Pour le ramasser, il faut aller de ce côté avant qu'il ne disparaisse (il clignote pendant sa dernière seconde), ce qui crée un choix risque/récompense avec les branches. Pièce `$` = points bonus, sablier `+2s` = bonus de temps, cœur `+1` = une vie (seulement s'il en manque une). Les objets sont dessinés avec `sf::CircleShape` et `sf::Text`, sans nouvelle image.
* **Abeille** : si elle touche le joueur (`getGlobalBounds().findIntersection()`), il perd du temps et son combo. Sa vitesse dépend de la difficulté, ce qui donne un effet réel aux niveaux.

# 4. Explication d'une fonction : `chop(Side side)`

`chop` est appelée quand le joueur appuie sur Gauche ou Droite pendant l'état `Playing`. Dans l'ordre, elle :

1. place le joueur du côté choisi, incrémente `chops` et `combo`, met à jour `bestCombo` ;
2. calcule le multiplicateur (`getComboMultiplier`) et ajoute ce nombre de points au score ;
3. ajoute du temps avec la formule du jeu de base `2 / chops + chopTimeBonus` (le bonus dépend de la difficulté) en le limitant au maximum ;
4. positionne la hache, le joueur et la bûche (qui s'envole du côté opposé) et joue le son ;
5. fait descendre les branches avec `updateBranches()` ;
6. ramasse l'objet s'il est du côté du joueur (`collectItem`), sinon essaie d'en créer un (`trySpawnCollectible`).

La collision avec la branche du bas est ensuite vérifiée dans la mise à jour de la boucle principale.

Autres fonctions créées : `drawMenuOptions()` (réutilisée pour le menu principal **et** le choix de difficulté), `loadHighScores()`/`saveHighScores()`/`insertHighScore()`, `positionBranchSprites()`, `drawHud()`. La structure `Session` et sa méthode `reset()` permettent de **recommencer une partie** (Entrée à l'écran de fin) sans relancer l'application.

# 5. Défis rencontrés et solutions

* **Gestion des écrans** : le code de base n'avait qu'un booléen `paused`. Solution : une énumération `GameState` et un `switch` pour les événements et l'affichage de chaque état.
* **Répétitions** : les trois nuages avaient trois blocs de code identiques ; ils sont maintenant dans un `std::vector<Cloud>` parcouru par une boucle. Les textes utilisent `makeText()` et `drawCenteredText()`.
* **Saut de temps après une pause** : `clock.restart()` au moment de reprendre évite que la barre se vide d'un coup.
* **Collision répétée** : après une perte de vie, la branche du bas est retirée (`Side::NONE`).
* **Accents** : les chaînes UTF-8 sont converties avec `sf::String::fromUtf8()` et l'option `/utf-8` est ajoutée au projet Visual Studio.
* **Ressources** : le chemin `"Graphics/arbre2.png"` (G majuscule) a été corrigé ; chaque chargement affiche un message d'erreur clair et le jeu quitte proprement si un fichier manque.
* **Développement sous Linux** : je travaille sur Linux (Ubuntu), donc le jeu a été compilé et testé avec g++ 13 et SFML 3.1 (`g++ -std=c++17 TimberFinal-2026.cpp -lsfml-graphics -lsfml-window -lsfml-audio -lsfml-system`). Pour que le même code fonctionne aussi sous Windows, `localtime_s` (Windows seulement) est utilisé avec `#ifdef _WIN32` et `localtime_r` sinon, et les chemins respectent les majuscules/minuscules (Linux les distingue). Le projet Visual Studio (`.sln`, `.vcxproj`) est conservé pour l'environnement du cours.
* **Résolutions d'écran** : une `sf::View` 1920×1080 adapte le jeu à tous les écrans.

**Tests réalisés (sous Linux)** : navigation complète des menus, les trois niveaux, coups à gauche/droite, perte des 3 vies, temps écoulé, ramassage des trois objets, piqûre d'abeille, pause/reprise, saisie du nom, sauvegarde et relecture de `highscores.txt` après relance, rejouer et retour au menu.

![Choix de la difficulté](captures/difficulte.jpg){width=40%} ![Fin de partie et classement](captures/fin_classement.jpg){width=40%}

# 6. Ressources et utilisation de l'IA

**Ressources** : images, sons et police (`KOMIKAP_.ttf`) proviennent du projet Timber fourni en classe ; aucune ressource externe ajoutée.

**Utilisation de l'IA** : un assistant d'IA (Claude) a été utilisé pour proposer du code pour les nouvelles fonctionnalités et pour la rédaction de ce rapport. Le code a été relu, compilé, testé et ajusté ; je suis en mesure d'en expliquer le fonctionnement.
