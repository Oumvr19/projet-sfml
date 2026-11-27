// =============================================================================
// Timber : La Revanche du Bucheron
// Version enrichie du jeu Timber (demo du cours INFO4006) - SFML 3.1 / C++17
// Auteur : Oumar Mohamed Lamine Dicko - NI : A00221609
//
// Ajouts par rapport a la version de base :
//   1. Menu principal (Jouer / Instructions / Meilleurs scores / Quitter)
//   2. Trois niveaux de difficulte (Facile / Normal / Difficile)
//   3. Nouvelles mecaniques : 3 vies + objets a collectionner
//      (piece d'or = points bonus, sablier = bonus de temps, coeur = vie)
//      + l'abeille devient un danger (piqure = perte de temps)
//   4. Pointage ameliore : multiplicateur de combo, points bonus,
//      record personnel et classement des 5 meilleurs (highscores.txt)
//
// Gestion des etats : MainMenu, Instructions, HighScores, DifficultySelect,
//                     Playing, Paused, GameOver
// =============================================================================

#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>

#include <algorithm> // std::sort, std::min, std::max
#include <array>
#include <cmath>     // std::sin pour l'animation des objets
#include <ctime>     // Date et heure pour l'historique des scores
#include <fstream>   // Lecture / ecriture des fichiers de scores
#include <iomanip>   // std::put_time
#include <iostream>  // Messages d'erreur dans la console
#include <optional>
#include <random>    // Nombres aleatoires (abeille, nuages, branches, objets)
#include <sstream>   // Construction des chaines affichees
#include <string>
#include <vector>

// -----------------------------------------------------------------------------
// Constantes generales
// -----------------------------------------------------------------------------
// Le jeu est concu pour une resolution logique de 1920x1080. Une sf::View
// adapte automatiquement l'affichage a la resolution reelle de l'ecran.
constexpr float WORLD_WIDTH = 1920.f;
constexpr float WORLD_HEIGHT = 1080.f;

constexpr std::size_t NUM_BRANCHES = 6;      // 6 branches qui descendent sur l'arbre
constexpr std::size_t MAX_HIGH_SCORES = 5;   // Taille du classement
constexpr int MAX_LIVES = 3;                 // Nombre de vies au depart
constexpr std::size_t MAX_NAME_LENGTH = 12;  // Longueur maximale du nom du joueur

const std::string HIGH_SCORE_FILE = "highscores.txt"; // Classement (top 5)
const std::string HISTORY_FILE = "scores.txt";        // Historique de toutes les parties

// Positions du joueur, de la hache et de la buche (reprises du jeu de base)
constexpr float PLAYER_LEFT_X = 580.f;
constexpr float PLAYER_RIGHT_X = 1200.f;
constexpr float PLAYER_Y = 580.f;
constexpr float AXE_POSITION_LEFT = 700.f;
constexpr float AXE_POSITION_RIGHT = 1075.f;
constexpr float AXE_Y = 710.f;
constexpr float LOG_START_X = 810.f;
constexpr float LOG_START_Y = 720.f;
constexpr float OFF_SCREEN = 3000.f;         // Coordonnee utilisee pour cacher un sprite

// -----------------------------------------------------------------------------
// Enumerations et structures
// -----------------------------------------------------------------------------
enum class Side { LEFT, RIGHT, NONE };   // Cote du joueur / d'une branche / d'un objet

// Les differents ecrans (etats) du jeu
enum class GameState { MainMenu, Instructions, HighScores, DifficultySelect, Playing, Paused, GameOver };

enum class Difficulty { Easy = 0, Normal = 1, Hard = 2 };

// Tous les parametres qui changent selon le niveau de difficulte.
struct DifficultySettings
{
    std::string name;          // Nom affiche
    int beeSpeedMin;           // Vitesse minimale de l'abeille (pixels/s)
    int beeSpeedMax;           // Vitesse maximale de l'abeille
    float startTime;           // Temps de depart (et maximum) de la barre
    float timeDrainRate;       // Vitesse a laquelle la barre de temps se vide
    float chopTimeBonus;       // Temps gagne a chaque coup de hache (de base)
    int branchRandomMax;       // Tirage 0..max : 0 = gauche, 1 = droite, sinon rien
    float collectibleChance;   // Probabilite qu'un objet apparaisse apres un coup
    float collectibleLifetime; // Duree de vie d'un objet (secondes)
    float beeStingPenalty;     // Temps perdu quand l'abeille pique le joueur
};

// Retourne les parametres du niveau choisi. Les valeurs ont ete ajustees en
// jouant : "Normal" reproduit le comportement de la version vue en classe.
DifficultySettings getDifficultySettings(Difficulty difficulty)
{
    switch (difficulty)
    {
    case Difficulty::Easy:
        // Abeille lente, plus de temps, moins de branches (2 chances sur 8).
        return { "Facile", 100, 200, 8.f, 0.75f, 0.25f, 7, 0.30f, 4.0f, 1.0f };
    case Difficulty::Hard:
        // Abeille tres rapide, barre qui se vide vite, branches 2 fois sur 3.
        return { "Difficile", 450, 700, 5.f, 1.35f, 0.12f, 2, 0.15f, 2.5f, 2.0f };
    case Difficulty::Normal:
    default:
        // Parametres comparables au jeu de base (abeille 200-399, 6 secondes).
        return { "Normal", 200, 399, 6.f, 1.0f, 0.15f, 4, 0.20f, 3.0f, 1.5f };
    }
}

// Une entree du classement
struct HighScoreEntry
{
    std::string name;
    int score = 0;
    std::string difficulty;
};

// Types d'objets a collectionner
enum class CollectibleType { Coin, Hourglass, Heart };

// Un objet qui apparait a cote de l'arbre pendant quelques secondes.
struct Collectible
{
    CollectibleType type = CollectibleType::Coin;
    Side side = Side::NONE;
    bool active = false;
    float lifetime = 0.f;  // Temps restant avant la disparition
    float age = 0.f;       // Sert a l'animation (rebond)
};

// Petit texte qui monte et disparait (ex. "+10", "-1 vie")
struct FloatingText
{
    sf::Text text;
    float life; // Secondes restantes
};

// Toutes les donnees d'une partie en cours. reset() permet de recommencer
// une partie sans relancer l'application.
struct Session
{
    Difficulty difficulty = Difficulty::Normal;
    DifficultySettings settings = getDifficultySettings(Difficulty::Normal);
    int score = 0;
    int lives = MAX_LIVES;
    int chops = 0;            // Nombre total de coups de hache
    int combo = 0;            // Coups reussis consecutifs (sans etre touche)
    int bestCombo = 0;
    float timeRemaining = 6.f;
    float hitFlashTimer = 0.f; // Clignotement du joueur apres une collision
    Side playerSide = Side::LEFT;
    std::array<Side, NUM_BRANCHES> branchPositions{};
    Collectible collectible;
    std::string gameOverReason;
    bool enteringName = false; // Le joueur saisit son nom pour le classement
    std::string playerName;

    void reset(Difficulty chosen)
    {
        difficulty = chosen;
        settings = getDifficultySettings(chosen);
        score = 0;
        lives = MAX_LIVES;
        chops = 0;
        combo = 0;
        bestCombo = 0;
        timeRemaining = settings.startTime;
        hitFlashTimer = 0.f;
        playerSide = Side::LEFT;
        branchPositions.fill(Side::NONE);
        collectible = Collectible{};
        gameOverReason.clear();
        enteringName = false;
        playerName.clear();
    }
};

// -----------------------------------------------------------------------------
// Fonctions utilitaires
// -----------------------------------------------------------------------------

// Convertit une chaine UTF-8 (avec accents) en sf::String pour l'affichage.
sf::String toSfString(const std::string& utf8)
{
    return sf::String::fromUtf8(utf8.begin(), utf8.end());
}

// Centre un texte autour du point (x, y)
void centerText(sf::Text& text, float x, float y)
{
    const sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin({ bounds.position.x + bounds.size.x / 2.f,
                     bounds.position.y + bounds.size.y / 2.f });
    text.setPosition({ x, y });
}

// Cree un texte deja configure (evite de repeter les memes 4 lignes partout)
sf::Text makeText(const sf::Font& font, const std::string& content, unsigned int size,
                  sf::Color color = sf::Color::White)
{
    sf::Text text(font, toSfString(content), size);
    text.setFillColor(color);
    text.setOutlineColor(sf::Color::Black);
    text.setOutlineThickness(size >= 40 ? 4.f : 2.f);
    return text;
}

// Dessine un texte centre en une seule ligne de code
void drawCenteredText(sf::RenderWindow& window, const sf::Font& font, const std::string& content,
                      unsigned int size, float y, sf::Color color = sf::Color::White)
{
    sf::Text text = makeText(font, content, size, color);
    centerText(text, WORLD_WIDTH / 2.f, y);
    window.draw(text);
}

// Charge une image dans une texture et affiche une erreur claire en cas d'echec
bool loadTexture(sf::Texture& texture, const std::string& filename)
{
    if (!texture.loadFromFile(filename))
    {
        std::cerr << "Impossible de charger la texture : " << filename << '\n';
        return false;
    }
    return true;
}

// Charge un son et affiche une erreur claire en cas d'echec
bool loadSound(sf::SoundBuffer& buffer, const std::string& filename)
{
    if (!buffer.loadFromFile(filename))
    {
        std::cerr << "Impossible de charger le son : " << filename << '\n';
        return false;
    }
    return true;
}

// Ajoute un texte flottant (retour visuel pour le joueur)
void addFloatingText(std::vector<FloatingText>& popups, const sf::Font& font,
                     const std::string& message, sf::Vector2f position, sf::Color color)
{
    sf::Text text = makeText(font, message, 50, color);
    centerText(text, position.x, position.y);
    popups.push_back({ text, 1.2f });
}

// -----------------------------------------------------------------------------
// Branches
// -----------------------------------------------------------------------------

// Fait descendre toutes les branches d'une position et en genere une nouvelle
// en haut. La probabilite d'avoir une branche depend de la difficulte.
void updateBranches(std::array<Side, NUM_BRANCHES>& branchPositions, std::mt19937& randomEngine,
                    int branchRandomMax)
{
    // On parcourt a l'envers pour ne pas ecraser une valeur encore utile.
    for (std::size_t i = NUM_BRANCHES - 1; i > 0; --i)
        branchPositions[i] = branchPositions[i - 1];

    // 0 = branche a gauche, 1 = branche a droite, 2..max = aucune branche.
    std::uniform_int_distribution<int> distribution(0, branchRandomMax);
    const int result = distribution(randomEngine);

    if (result == 0)
        branchPositions[0] = Side::LEFT;
    else if (result == 1)
        branchPositions[0] = Side::RIGHT;
    else
        branchPositions[0] = Side::NONE;
}

// Place les sprites des branches selon le tableau branchPositions
void positionBranchSprites(std::array<sf::Sprite, NUM_BRANCHES>& branches,
                           const std::array<Side, NUM_BRANCHES>& branchPositions)
{
    for (std::size_t i = 0; i < NUM_BRANCHES; ++i)
    {
        const float height = static_cast<float>(i * 150);
        if (branchPositions[i] == Side::LEFT)
        {
            branches[i].setPosition({ 610.f, height });
            branches[i].setRotation(sf::degrees(180.f));
        }
        else if (branchPositions[i] == Side::RIGHT)
        {
            branches[i].setPosition({ 1330.f, height });
            branches[i].setRotation(sf::degrees(0.f));
        }
        else
        {
            branches[i].setPosition({ OFF_SCREEN, height });
        }
    }
}

// -----------------------------------------------------------------------------
// Pointage : multiplicateur, classement et historique
// -----------------------------------------------------------------------------

// Le multiplicateur augmente de 1 tous les 10 coups consecutifs (maximum x5).
int getComboMultiplier(int combo)
{
    return std::min(1 + combo / 10, 5);
}

// Lit le fichier du classement. Format d'une ligne : score;difficulte;nom
std::vector<HighScoreEntry> loadHighScores(const std::string& filename)
{
    std::vector<HighScoreEntry> entries;
    std::ifstream inputFile(filename);
    if (!inputFile)
        return entries; // Premier lancement : aucun fichier, classement vide

    std::string line;
    while (std::getline(inputFile, line) && entries.size() < MAX_HIGH_SCORES)
    {
        std::istringstream lineStream(line);
        std::string scoreField;
        HighScoreEntry entry;
        if (std::getline(lineStream, scoreField, ';') &&
            std::getline(lineStream, entry.difficulty, ';') &&
            std::getline(lineStream, entry.name))
        {
            try
            {
                entry.score = std::stoi(scoreField);
                entries.push_back(entry);
            }
            catch (const std::exception&)
            {
                std::cerr << "Ligne ignoree dans " << filename << " : " << line << '\n';
            }
        }
    }

    std::sort(entries.begin(), entries.end(),
              [](const HighScoreEntry& a, const HighScoreEntry& b) { return a.score > b.score; });
    return entries;
}

// Reecrit le fichier du classement au complet
void saveHighScores(const std::string& filename, const std::vector<HighScoreEntry>& entries)
{
    std::ofstream outputFile(filename);
    if (!outputFile)
    {
        std::cerr << "Impossible d'ecrire " << filename << '\n';
        return;
    }
    for (const HighScoreEntry& entry : entries)
        outputFile << entry.score << ';' << entry.difficulty << ';' << entry.name << '\n';
}

// Vrai si le pointage merite une place dans le top 5
bool qualifiesForHighScores(const std::vector<HighScoreEntry>& entries, int score)
{
    if (score <= 0)
        return false;
    return entries.size() < MAX_HIGH_SCORES || score > entries.back().score;
}

// Insere un pointage a la bonne place et garde seulement les 5 meilleurs
void insertHighScore(std::vector<HighScoreEntry>& entries, const HighScoreEntry& newEntry)
{
    const auto position = std::find_if(entries.begin(), entries.end(),
        [&](const HighScoreEntry& entry) { return newEntry.score > entry.score; });
    entries.insert(position, newEntry);
    if (entries.size() > MAX_HIGH_SCORES)
        entries.resize(MAX_HIGH_SCORES);
}

// Meilleur pointage personnel (premier du classement)
int getBestScore(const std::vector<HighScoreEntry>& entries)
{
    return entries.empty() ? 0 : entries.front().score;
}

// Ajoute la partie a l'historique (fonction du jeu de base, rendue portable)
void appendScoreHistory(int playerScore, const std::string& playerName, const std::string& difficulty)
{
    const std::time_t now = std::time(nullptr);
    std::tm localTime{};
#ifdef _WIN32
    const bool timeValid = (localtime_s(&localTime, &now) == 0);
#else
    const bool timeValid = (localtime_r(&now, &localTime) != nullptr);
#endif

    std::ofstream outputFile(HISTORY_FILE, std::ios::app);
    if (!outputFile)
    {
        std::cerr << "Impossible d'ouvrir " << HISTORY_FILE << " pour l'ecriture.\n";
        return;
    }

    outputFile << "Timber Scores on : ";
    if (timeValid)
        outputFile << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S");
    else
        outputFile << "date inconnue";

    outputFile << "\nPlayer Name : " << playerName << "\tScore: " << playerScore
               << "\tNiveau: " << difficulty << "\n\n";
}

// -----------------------------------------------------------------------------
// Objets a collectionner
// -----------------------------------------------------------------------------

// Position a l'ecran d'un objet selon son cote (au sol, a cote du joueur)
sf::Vector2f getCollectiblePosition(const Collectible& item)
{
    const float x = (item.side == Side::LEFT) ? 470.f : 1450.f;
    const float bounce = std::sin(item.age * 6.f) * 12.f; // Petit rebond
    return { x, 860.f + bounce };
}

// Tente de faire apparaitre un objet apres un coup de hache. L'objet apparait
// toujours du cote OPPOSE au joueur : il doit prendre un risque pour l'attraper.
void trySpawnCollectible(Session& session, std::mt19937& randomEngine)
{
    if (session.collectible.active)
        return;

    std::uniform_real_distribution<float> chance(0.f, 1.f);
    if (chance(randomEngine) > session.settings.collectibleChance)
        return;

    Collectible& item = session.collectible;
    const float typeRoll = chance(randomEngine);
    if (typeRoll < 0.12f && session.lives < MAX_LIVES)
        item.type = CollectibleType::Heart;       // Rare, seulement si une vie manque
    else if (typeRoll < 0.45f)
        item.type = CollectibleType::Hourglass;
    else
        item.type = CollectibleType::Coin;

    item.side = (session.playerSide == Side::LEFT) ? Side::RIGHT : Side::LEFT;
    item.lifetime = session.settings.collectibleLifetime;
    item.age = 0.f;
    item.active = true;
}

// Applique l'effet de l'objet ramasse et affiche un retour visuel
void collectItem(Session& session, std::vector<FloatingText>& popups, const sf::Font& font)
{
    Collectible& item = session.collectible;
    const sf::Vector2f position = getCollectiblePosition(item) - sf::Vector2f{ 0.f, 120.f };

    switch (item.type)
    {
    case CollectibleType::Coin:
    {
        // Points bonus, eux aussi multiplies par le combo
        const int bonus = 10 * getComboMultiplier(session.combo);
        session.score += bonus;
        addFloatingText(popups, font, "+" + std::to_string(bonus) + " pts", position, sf::Color::Yellow);
        break;
    }
    case CollectibleType::Hourglass:
        session.timeRemaining = std::min(session.timeRemaining + 2.f, session.settings.startTime);
        addFloatingText(popups, font, "+2 s", position, sf::Color::Cyan);
        break;
    case CollectibleType::Heart:
        session.lives = std::min(session.lives + 1, MAX_LIVES);
        addFloatingText(popups, font, "+1 vie", position, sf::Color(255, 90, 120));
        break;
    }
    item.active = false;
}

// Dessine l'objet avec des formes SFML (aucune image supplementaire requise)
void drawCollectible(sf::RenderWindow& window, const Collectible& item, const sf::Font& font)
{
    if (!item.active)
        return;

    // Clignote pendant la derniere seconde pour avertir le joueur
    if (item.lifetime < 1.f && static_cast<int>(item.lifetime * 10.f) % 2 == 0)
        return;

    const sf::Vector2f position = getCollectiblePosition(item);
    sf::CircleShape circle(40.f);
    circle.setOrigin({ 40.f, 40.f });
    circle.setPosition(position);
    circle.setOutlineThickness(5.f);

    std::string symbol;
    switch (item.type)
    {
    case CollectibleType::Coin:
        circle.setFillColor(sf::Color(255, 200, 0));
        circle.setOutlineColor(sf::Color(180, 120, 0));
        symbol = "$";
        break;
    case CollectibleType::Hourglass:
        circle.setFillColor(sf::Color(80, 200, 255));
        circle.setOutlineColor(sf::Color(20, 90, 160));
        symbol = "+2s";
        break;
    case CollectibleType::Heart:
        circle.setFillColor(sf::Color(230, 40, 80));
        circle.setOutlineColor(sf::Color(120, 0, 30));
        symbol = "+1";
        break;
    }
    window.draw(circle);

    sf::Text label = makeText(font, symbol, 34);
    centerText(label, position.x, position.y);
    window.draw(label);
}

// -----------------------------------------------------------------------------
// Affichage des menus et ecrans
// -----------------------------------------------------------------------------

// Assombrit l'arriere-plan pour rendre les menus lisibles
void drawDarkOverlay(sf::RenderWindow& window, std::uint8_t alpha)
{
    sf::RectangleShape overlay({ WORLD_WIDTH, WORLD_HEIGHT });
    overlay.setFillColor(sf::Color(0, 0, 0, alpha));
    window.draw(overlay);
}

// Fonction reutilisable : dessine une liste d'options et met en evidence
// l'option selectionnee (jaune, plus grosse, entouree de > <).
// Utilisee pour le menu principal ET pour le choix de la difficulte.
void drawMenuOptions(sf::RenderWindow& window, const sf::Font& font,
                     const std::vector<std::string>& options, std::size_t selectedIndex, float startY)
{
    for (std::size_t i = 0; i < options.size(); ++i)
    {
        const bool selected = (i == selectedIndex);
        const std::string label = selected ? "> " + options[i] + " <" : options[i];
        drawCenteredText(window, font, label, selected ? 80 : 60,
                         startY + static_cast<float>(i) * 110.f,
                         selected ? sf::Color::Yellow : sf::Color(220, 220, 220));
    }
}

void drawMainMenu(sf::RenderWindow& window, const sf::Font& font,
                  const std::vector<std::string>& options, std::size_t selectedIndex, int bestScore)
{
    drawDarkOverlay(window, 140);
    drawCenteredText(window, font, "TIMBER", 170, 170, sf::Color(255, 170, 40));
    drawCenteredText(window, font, "La Revanche du Bûcheron", 60, 310, sf::Color::White);
    drawMenuOptions(window, font, options, selectedIndex, 470);
    drawCenteredText(window, font, "Record personnel : " + std::to_string(bestScore), 40, 960,
                     sf::Color(255, 220, 120));
    drawCenteredText(window, font, "Flèches Haut/Bas pour choisir - Entrée pour valider", 30, 1030);
}

void drawDifficultyMenu(sf::RenderWindow& window, const sf::Font& font,
                        const std::vector<std::string>& options, std::size_t selectedIndex)
{
    drawDarkOverlay(window, 160);
    drawCenteredText(window, font, "Choisissez la difficulté", 90, 180, sf::Color(255, 170, 40));
    drawMenuOptions(window, font, options, selectedIndex, 380);

    // Description du niveau actuellement selectionne
    static const std::array<std::string, 3> descriptions = {
        "Abeille lente, plus de temps, peu de branches",
        "Comme le jeu original",
        "Abeille rapide, temps court, branches partout !" };
    drawCenteredText(window, font, descriptions[selectedIndex], 42, 780, sf::Color(180, 230, 255));
    drawCenteredText(window, font, "Entrée : commencer     Échap : retour", 32, 1000);
}

void drawInstructions(sf::RenderWindow& window, const sf::Font& font)
{
    drawDarkOverlay(window, 200);
    drawCenteredText(window, font, "Instructions", 90, 110, sf::Color(255, 170, 40));

    const std::vector<std::string> lines = {
        "OBJECTIF : couper l'arbre le plus longtemps possible sans vous faire écraser.",
        "Flèche GAUCHE / DROITE : se placer de ce côté et donner un coup de hache.",
        "Évitez les branches qui descendent : une branche de votre côté = -1 vie.",
        "Vous avez 3 vies. Chaque coup rajoute un peu de temps dans la barre rouge.",
        "Attention à l'abeille : une piqûre vous fait perdre du temps !",
        "Objets : pièce $ = points bonus, sablier +2s = temps, coeur +1 = une vie.",
        "Allez du côté de l'objet avant qu'il ne disparaisse pour le ramasser.",
        "COMBO : chaque 10 coups sans être touché augmente le multiplicateur (max x5).",
        "P ou Espace : pause      Échap : retour au menu" };

    float y = 250.f;
    for (const std::string& line : lines)
    {
        drawCenteredText(window, font, line, 36, y);
        y += 78.f;
    }
    drawCenteredText(window, font, "Appuyez sur Entrée ou Échap pour revenir", 34, 1020, sf::Color::Yellow);
}

// Affiche le classement ; la ligne du joueur peut etre mise en evidence
void drawHighScoreTable(sf::RenderWindow& window, const sf::Font& font,
                        const std::vector<HighScoreEntry>& entries, float startY)
{
    if (entries.empty())
    {
        drawCenteredText(window, font, "Aucun score enregistré pour le moment", 44, startY + 100.f);
        return;
    }
    for (std::size_t i = 0; i < entries.size(); ++i)
    {
        std::ostringstream line;
        line << (i + 1) << ".  " << entries[i].name << "  -  " << entries[i].score
             << "  (" << entries[i].difficulty << ")";
        const sf::Color color = (i == 0) ? sf::Color(255, 215, 0) : sf::Color::White;
        drawCenteredText(window, font, line.str(), 50, startY + static_cast<float>(i) * 80.f, color);
    }
}

void drawHighScoresScreen(sf::RenderWindow& window, const sf::Font& font,
                          const std::vector<HighScoreEntry>& entries)
{
    drawDarkOverlay(window, 200);
    drawCenteredText(window, font, "Meilleurs scores", 100, 160, sf::Color(255, 170, 40));
    drawHighScoreTable(window, font, entries, 340);
    drawCenteredText(window, font, "Appuyez sur Entrée ou Échap pour revenir", 34, 1000, sf::Color::Yellow);
}

// Interface pendant la partie : score, multiplicateur, vies, record, niveau
void drawHud(sf::RenderWindow& window, const sf::Font& font, const Session& session, int bestScore)
{
    sf::Text scoreText = makeText(font, "Score = " + std::to_string(session.score), 90);
    scoreText.setPosition({ 20.f, 10.f });
    window.draw(scoreText);

    const int multiplier = getComboMultiplier(session.combo);
    sf::Text comboText = makeText(font, "Combo " + std::to_string(session.combo) +
                                  "   x" + std::to_string(multiplier), 45,
                                  multiplier > 1 ? sf::Color(255, 220, 0) : sf::Color::White);
    comboText.setPosition({ 25.f, 130.f });
    window.draw(comboText);

    sf::Text bestText = makeText(font, "Record : " + std::to_string(std::max(bestScore, session.score)) +
                                 "   Niveau : " + session.settings.name, 32, sf::Color(255, 220, 120));
    bestText.setPosition({ 25.f, 195.f });
    window.draw(bestText);

    // Vies : 3 coeurs (cercles) en haut a droite ; les vies perdues sont grises
    sf::Text livesLabel = makeText(font, "Vies", 45);
    livesLabel.setPosition({ 1500.f, 25.f });
    window.draw(livesLabel);
    for (int i = 0; i < MAX_LIVES; ++i)
    {
        sf::CircleShape heart(28.f);
        heart.setPosition({ 1620.f + static_cast<float>(i) * 80.f, 30.f });
        heart.setFillColor(i < session.lives ? sf::Color(230, 40, 80) : sf::Color(80, 80, 80));
        heart.setOutlineThickness(4.f);
        heart.setOutlineColor(sf::Color::Black);
        window.draw(heart);
    }
}

void drawGameOverScreen(sf::RenderWindow& window, const sf::Font& font, const Session& session,
                        const std::vector<HighScoreEntry>& entries)
{
    drawDarkOverlay(window, 170);
    drawCenteredText(window, font, "PARTIE TERMINÉE", 110, 110, sf::Color(255, 80, 60));
    drawCenteredText(window, font, session.gameOverReason, 50, 220);
    drawCenteredText(window, font, "Score final : " + std::to_string(session.score) +
                     "     Meilleur combo : " + std::to_string(session.bestCombo), 55, 310, sf::Color::Yellow);

    if (session.enteringName)
    {
        // Saisie du nom pour entrer dans le top 5
        drawCenteredText(window, font, "Nouveau record ! Entrez votre nom :", 60, 480, sf::Color(120, 255, 120));
        drawCenteredText(window, font, session.playerName + "_", 80, 600, sf::Color::White);
        drawCenteredText(window, font, "Entrée : valider", 34, 760);
    }
    else
    {
        drawHighScoreTable(window, font, entries, 450);
        drawCenteredText(window, font, "Entrée : rejouer     Échap : menu principal", 40, 1010, sf::Color::Yellow);
    }
}

// =============================================================================
// Programme principal
// =============================================================================
int main()
{
    // -------------------------------------------------------------------------
    // Fenetre plein ecran + vue logique 1920x1080 (s'adapte a tous les ecrans)
    // -------------------------------------------------------------------------
    const sf::VideoMode desktopMode = sf::VideoMode::getDesktopMode();
    sf::RenderWindow window(desktopMode, "Timber : La Revanche du Bucheron",
                            sf::Style::Default, sf::State::Fullscreen);
    window.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, { WORLD_WIDTH, WORLD_HEIGHT })));
    window.setVerticalSyncEnabled(true);
    window.setKeyRepeatEnabled(false); // Une seule action par pression de touche

    std::random_device randomDevice;
    std::mt19937 randomEngine(randomDevice());
    std::uniform_int_distribution<int> beeHeightDistribution(500, 999);
    std::uniform_int_distribution<int> cloudSpeedDistribution(0, 199);
    std::uniform_int_distribution<int> cloudHeightDistribution(-150, 299);

    // -------------------------------------------------------------------------
    // Chargement des ressources (le jeu quitte proprement si une ressource manque)
    // -------------------------------------------------------------------------
    sf::Texture textureBackground, textureTree, textureTreeBackground, textureBee, textureCloud,
                textureBranch, texturePlayer, textureRIP, textureAxe, textureLog;

    if (!loadTexture(textureBackground, "graphics/background.png") ||
        !loadTexture(textureTree, "graphics/tree.png") ||
        !loadTexture(textureTreeBackground, "graphics/arbre2.png") || // "Graphics" -> "graphics"
        !loadTexture(textureBee, "graphics/bee.png") ||
        !loadTexture(textureCloud, "graphics/cloud.png") ||
        !loadTexture(textureBranch, "graphics/branch.png") ||
        !loadTexture(texturePlayer, "graphics/player.png") ||
        !loadTexture(textureRIP, "graphics/rip.png") ||
        !loadTexture(textureAxe, "graphics/axe.png") ||
        !loadTexture(textureLog, "graphics/log.png"))
    {
        return -1;
    }

    sf::Font font;
    if (!font.openFromFile("fonts/KOMIKAP_.ttf"))
    {
        std::cerr << "Impossible de charger fonts/KOMIKAP_.ttf\n";
        return -1;
    }

    sf::SoundBuffer chopBuffer, deathBuffer, ootBuffer;
    if (!loadSound(chopBuffer, "sound/chop.wav") ||
        !loadSound(deathBuffer, "sound/death.wav") ||
        !loadSound(ootBuffer, "sound/out_of_time.wav"))
    {
        return -1;
    }
    sf::Sound chopSound(chopBuffer);
    sf::Sound deathSound(deathBuffer);
    sf::Sound outOfTimeSound(ootBuffer);

    // -------------------------------------------------------------------------
    // Sprites du decor
    // -------------------------------------------------------------------------
    sf::Sprite spriteBackground(textureBackground);
    sf::Sprite spriteTree(textureTree);
    spriteTree.setPosition({ 810.f, 0.f });

    std::vector<sf::Sprite> backgroundTrees;
    for (int i = 0; i < 3; ++i)
    {
        sf::Sprite tree(textureTreeBackground);
        tree.setPosition({ static_cast<float>(i * 150), 150.f + i * 50.f });
        backgroundTrees.push_back(tree);
    }

    // Abeille
    sf::Sprite spriteBee(textureBee);
    spriteBee.setPosition({ OFF_SCREEN, 500.f });
    bool beeActive = false;
    float beeSpeed = 0.f;

    // Nuages : un tableau remplace les 3 blocs de code identiques du jeu de base
    struct Cloud { sf::Sprite sprite; bool active; float speed; };
    std::vector<Cloud> clouds;
    for (int i = 0; i < 3; ++i)
    {
        Cloud cloud{ sf::Sprite(textureCloud), false, 0.f };
        cloud.sprite.setPosition({ 0.f, i * 250.f });
        clouds.push_back(cloud);
    }

    // Branches
    std::array<sf::Sprite, NUM_BRANCHES> branches = {
        sf::Sprite(textureBranch), sf::Sprite(textureBranch), sf::Sprite(textureBranch),
        sf::Sprite(textureBranch), sf::Sprite(textureBranch), sf::Sprite(textureBranch) };
    for (sf::Sprite& branch : branches)
    {
        branch.setOrigin({ 220.f, 20.f });
        branch.setPosition({ OFF_SCREEN, OFF_SCREEN });
    }

    // Joueur, pierre tombale, hache et buche
    sf::Sprite spritePlayer(texturePlayer);
    sf::Sprite spriteRIP(textureRIP);
    sf::Sprite spriteAxe(textureAxe);
    sf::Sprite spriteLog(textureLog);
    bool logActive = false;
    float logSpeedX = 1000.f;
    constexpr float LOG_SPEED_Y = -1500.f;

    // Barre de temps
    constexpr float TIME_BAR_WIDTH = 400.f;
    constexpr float TIME_BAR_HEIGHT = 50.f;
    sf::RectangleShape timeBar({ TIME_BAR_WIDTH, TIME_BAR_HEIGHT });
    timeBar.setFillColor(sf::Color::Red);
    timeBar.setOutlineThickness(5.f);
    timeBar.setOutlineColor(sf::Color(250, 150, 100));
    timeBar.setPosition({ WORLD_WIDTH / 2.f - TIME_BAR_WIDTH / 2.f, 980.f });

    // -------------------------------------------------------------------------
    // Etat du jeu
    // -------------------------------------------------------------------------
    GameState state = GameState::MainMenu;
    const std::vector<std::string> mainMenuOptions = { "Jouer", "Instructions", "Meilleurs scores", "Quitter" };
    const std::vector<std::string> difficultyOptions = { "Facile", "Normal", "Difficile" };
    std::size_t mainMenuIndex = 0;
    std::size_t difficultyIndex = 1; // "Normal" selectionne par defaut

    std::vector<HighScoreEntry> highScores = loadHighScores(HIGH_SCORE_FILE);
    Session session;
    std::vector<FloatingText> popups;
    sf::Clock clock;

    // --- Petites fonctions locales (lambdas) qui partagent les variables du main ---

    // Remet le decor dans sa position de depart et lance une nouvelle partie
    auto startNewGame = [&](Difficulty difficulty)
    {
        session.reset(difficulty);
        popups.clear();
        spritePlayer.setPosition({ PLAYER_LEFT_X, PLAYER_Y });
        spritePlayer.setColor(sf::Color::White);
        spriteRIP.setPosition({ OFF_SCREEN, OFF_SCREEN });
        spriteAxe.setPosition({ OFF_SCREEN, AXE_Y });
        spriteLog.setPosition({ LOG_START_X, LOG_START_Y });
        logActive = false;
        beeActive = false;
        spriteBee.setPosition({ OFF_SCREEN, 500.f });
        positionBranchSprites(branches, session.branchPositions);
        state = GameState::Playing;
        clock.restart();
    };

    // Termine la partie et prepare l'ecran de fin
    auto endGame = [&](const std::string& reason)
    {
        session.gameOverReason = reason;
        state = GameState::GameOver;
        spriteRIP.setPosition({ session.playerSide == Side::LEFT ? 560.f : 1220.f, 620.f });
        spritePlayer.setPosition({ OFF_SCREEN, PLAYER_Y });
        spriteAxe.setPosition({ OFF_SCREEN, AXE_Y });
        session.enteringName = qualifiesForHighScores(highScores, session.score);
        if (!session.enteringName)
            appendScoreHistory(session.score, "Anonyme", session.settings.name);
    };

    // Le joueur perd une vie (branche). La branche est "cassee" pour qu'il
    // ne soit pas touche une deuxieme fois par la meme branche.
    auto loseLife = [&]()
    {
        session.lives--;
        session.combo = 0;                         // Le combo est perdu
        session.branchPositions[NUM_BRANCHES - 1] = Side::NONE;
        session.hitFlashTimer = 1.f;
        deathSound.play();
        addFloatingText(popups, font, "-1 vie !", spritePlayer.getPosition() + sf::Vector2f{ 75.f, -40.f },
                        sf::Color(255, 60, 60));
        if (session.lives <= 0)
            endGame("Écrasé par une branche !");
    };

    // Un coup de hache du cote choisi (gauche ou droite)
    auto chop = [&](Side side)
    {
        session.playerSide = side;
        session.chops++;
        session.combo++;
        session.bestCombo = std::max(session.bestCombo, session.combo);

        // Points : 1 par coup, multiplies par le combo
        const int multiplier = getComboMultiplier(session.combo);
        session.score += multiplier;
        if (multiplier > 1 && session.combo % 10 == 0)
            addFloatingText(popups, font, "Combo x" + std::to_string(multiplier) + " !",
                            { WORLD_WIDTH / 2.f, 400.f }, sf::Color::Yellow);

        // Temps gagne : formule du jeu de base, adaptee a la difficulte
        session.timeRemaining += (2.f / static_cast<float>(session.chops)) + session.settings.chopTimeBonus;
        session.timeRemaining = std::min(session.timeRemaining, session.settings.startTime);

        const bool left = (side == Side::LEFT);
        spriteAxe.setPosition({ left ? AXE_POSITION_LEFT : AXE_POSITION_RIGHT, AXE_Y });
        spritePlayer.setPosition({ left ? PLAYER_LEFT_X : PLAYER_RIGHT_X, PLAYER_Y });
        spriteLog.setPosition({ LOG_START_X, LOG_START_Y });
        logSpeedX = left ? 5000.f : -5000.f; // La buche part du cote oppose
        logActive = true;
        chopSound.play();

        updateBranches(session.branchPositions, randomEngine, session.settings.branchRandomMax);

        // Ramasser l'objet si le joueur est de son cote, sinon peut-etre en creer un
        if (session.collectible.active && session.collectible.side == session.playerSide)
            collectItem(session, popups, font);
        else
            trySpawnCollectible(session, randomEngine);
    };

    // -------------------------------------------------------------------------
    // Boucle principale
    // -------------------------------------------------------------------------
    while (window.isOpen())
    {
        // ======================= EVENEMENTS =======================
        while (const std::optional<sf::Event> event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                window.close();

            // Saisie du nom (seulement a la fin d'une partie qui entre dans le top 5)
            if (const auto* textEvent = event->getIf<sf::Event::TextEntered>())
            {
                if (state == GameState::GameOver && session.enteringName)
                {
                    if (textEvent->unicode == U'\b' && !session.playerName.empty())
                        session.playerName.pop_back();
                    else if (textEvent->unicode >= 32 && textEvent->unicode <= 126 &&
                             textEvent->unicode != ';' && session.playerName.size() < MAX_NAME_LENGTH)
                        session.playerName += static_cast<char>(textEvent->unicode);
                }
            }

            // La hache disparait quand la touche est relachee (comme le jeu de base)
            if (event->is<sf::Event::KeyReleased>() && state == GameState::Playing)
                spriteAxe.setPosition({ OFF_SCREEN, AXE_Y });

            const auto* keyEvent = event->getIf<sf::Event::KeyPressed>();
            if (!keyEvent)
                continue;
            const sf::Keyboard::Key key = keyEvent->code;
            const bool up = (key == sf::Keyboard::Key::Up || key == sf::Keyboard::Key::W);
            const bool down = (key == sf::Keyboard::Key::Down || key == sf::Keyboard::Key::S);
            const bool enter = (key == sf::Keyboard::Key::Enter);
            const bool escape = (key == sf::Keyboard::Key::Escape);

            switch (state)
            {
            case GameState::MainMenu:
                if (up)
                    mainMenuIndex = (mainMenuIndex + mainMenuOptions.size() - 1) % mainMenuOptions.size();
                else if (down)
                    mainMenuIndex = (mainMenuIndex + 1) % mainMenuOptions.size();
                else if (enter)
                {
                    if (mainMenuIndex == 0)      state = GameState::DifficultySelect;
                    else if (mainMenuIndex == 1) state = GameState::Instructions;
                    else if (mainMenuIndex == 2) state = GameState::HighScores;
                    else                         window.close();
                }
                else if (escape)
                    window.close();
                break;

            case GameState::Instructions:
            case GameState::HighScores:
                if (enter || escape)
                    state = GameState::MainMenu;
                break;

            case GameState::DifficultySelect:
                if (up)
                    difficultyIndex = (difficultyIndex + difficultyOptions.size() - 1) % difficultyOptions.size();
                else if (down)
                    difficultyIndex = (difficultyIndex + 1) % difficultyOptions.size();
                else if (enter)
                    startNewGame(static_cast<Difficulty>(difficultyIndex));
                else if (escape)
                    state = GameState::MainMenu;
                break;

            case GameState::Playing:
                if (key == sf::Keyboard::Key::Left)
                    chop(Side::LEFT);
                else if (key == sf::Keyboard::Key::Right)
                    chop(Side::RIGHT);
                else if (key == sf::Keyboard::Key::P || key == sf::Keyboard::Key::Space)
                    state = GameState::Paused;
                else if (escape)
                    state = GameState::MainMenu;
                break;

            case GameState::Paused:
                if (key == sf::Keyboard::Key::P || key == sf::Keyboard::Key::Space || enter)
                {
                    state = GameState::Playing;
                    clock.restart(); // Evite un "saut" de temps apres la pause
                }
                else if (escape)
                    state = GameState::MainMenu;
                break;

            case GameState::GameOver:
                if (session.enteringName)
                {
                    if (enter)
                    {
                        if (session.playerName.empty())
                            session.playerName = "Joueur";
                        insertHighScore(highScores, { session.playerName, session.score, session.settings.name });
                        saveHighScores(HIGH_SCORE_FILE, highScores);
                        appendScoreHistory(session.score, session.playerName, session.settings.name);
                        session.enteringName = false;
                    }
                }
                else if (enter)
                    startNewGame(session.difficulty); // Rejouer sans relancer l'application
                else if (escape)
                    state = GameState::MainMenu;
                break;
            }
        } // Fin des evenements

        if (!window.isOpen())
            break;

        // ======================= MISE A JOUR =======================
        const float deltaTime = clock.restart().asSeconds();

        // Les nuages bougent dans tous les ecrans (decor vivant derriere les menus)
        if (state != GameState::Paused)
        {
            for (Cloud& cloud : clouds)
            {
                if (!cloud.active)
                {
                    cloud.speed = static_cast<float>(cloudSpeedDistribution(randomEngine));
                    cloud.sprite.setPosition({ -300.f, static_cast<float>(cloudHeightDistribution(randomEngine)) });
                    cloud.active = true;
                }
                else
                {
                    cloud.sprite.move({ cloud.speed * deltaTime, 0.f });
                    if (cloud.sprite.getPosition().x > WORLD_WIDTH)
                        cloud.active = false;
                }
            }
        }

        // Textes flottants : montent et s'effacent
        for (FloatingText& popup : popups)
        {
            popup.life -= deltaTime;
            popup.text.move({ 0.f, -80.f * deltaTime });
            const auto alpha = static_cast<std::uint8_t>(255.f * std::clamp(popup.life / 1.2f, 0.f, 1.f));
            sf::Color color = popup.text.getFillColor();
            color.a = alpha;
            popup.text.setFillColor(color);
            popup.text.setOutlineColor(sf::Color(0, 0, 0, alpha));
        }
        popups.erase(std::remove_if(popups.begin(), popups.end(),
                                    [](const FloatingText& p) { return p.life <= 0.f; }),
                     popups.end());

        if (state == GameState::Playing)
        {
            // --- Barre de temps ---
            session.timeRemaining -= deltaTime * session.settings.timeDrainRate;
            const float ratio = std::max(0.f, session.timeRemaining / session.settings.startTime);
            timeBar.setSize({ TIME_BAR_WIDTH * ratio, TIME_BAR_HEIGHT });
            if (session.timeRemaining <= 0.f)
            {
                session.timeRemaining = 0.f;
                outOfTimeSound.play();
                endGame("Temps écoulé !");
            }

            // --- Abeille : vitesse selon la difficulte ; elle pique le joueur ---
            if (!beeActive)
            {
                std::uniform_int_distribution<int> beeSpeedDistribution(session.settings.beeSpeedMin,
                                                                        session.settings.beeSpeedMax);
                beeSpeed = static_cast<float>(beeSpeedDistribution(randomEngine));
                spriteBee.setPosition({ 2000.f, static_cast<float>(beeHeightDistribution(randomEngine)) });
                beeActive = true;
            }
            else
            {
                spriteBee.move({ -beeSpeed * deltaTime, 0.f });
                if (spriteBee.getPosition().x < -100.f)
                    beeActive = false;

                // Collision abeille / joueur : perte de temps et du combo
                if (spriteBee.getGlobalBounds().findIntersection(spritePlayer.getGlobalBounds()))
                {
                    session.timeRemaining -= session.settings.beeStingPenalty;
                    session.combo = 0;
                    beeActive = false;
                    std::ostringstream message;
                    message << "Piqûre ! -" << session.settings.beeStingPenalty << " s";
                    addFloatingText(popups, font, message.str(),
                                    spritePlayer.getPosition() + sf::Vector2f{ 75.f, -40.f }, sf::Color(255, 160, 0));
                }
            }

            // --- Branches ---
            positionBranchSprites(branches, session.branchPositions);

            // --- Buche qui s'envole ---
            if (logActive)
            {
                spriteLog.move({ logSpeedX * deltaTime, LOG_SPEED_Y * deltaTime });
                if (spriteLog.getPosition().x < -100.f || spriteLog.getPosition().x > 2000.f)
                {
                    logActive = false;
                    spriteLog.setPosition({ LOG_START_X, LOG_START_Y });
                }
            }

            // --- Objet a collectionner : vieillit puis disparait ---
            if (session.collectible.active)
            {
                session.collectible.lifetime -= deltaTime;
                session.collectible.age += deltaTime;
                if (session.collectible.lifetime <= 0.f)
                    session.collectible.active = false;
            }

            // --- Clignotement du joueur apres une collision ---
            if (session.hitFlashTimer > 0.f)
            {
                session.hitFlashTimer -= deltaTime;
                const bool visible = static_cast<int>(session.hitFlashTimer * 10.f) % 2 == 0;
                spritePlayer.setColor(visible ? sf::Color::White : sf::Color(255, 80, 80, 120));
            }
            else
            {
                spritePlayer.setColor(sf::Color::White);
            }

            // --- Collision avec une branche (la branche du bas est du cote du joueur) ---
            if (state == GameState::Playing && session.branchPositions[NUM_BRANCHES - 1] == session.playerSide)
                loseLife();
        }

        // ======================= AFFICHAGE =======================
        window.clear();
        window.draw(spriteBackground);
        for (const sf::Sprite& tree : backgroundTrees)
            window.draw(tree);
        for (const Cloud& cloud : clouds)
            window.draw(cloud.sprite);
        window.draw(spriteTree);

        const bool inGame = (state == GameState::Playing || state == GameState::Paused ||
                             state == GameState::GameOver);
        if (inGame)
        {
            for (const sf::Sprite& branch : branches)
                window.draw(branch);
            window.draw(spritePlayer);
            window.draw(spriteAxe);
            window.draw(spriteLog);
            window.draw(spriteRIP);
            drawCollectible(window, session.collectible, font);
            window.draw(spriteBee);
            window.draw(timeBar);
            for (const FloatingText& popup : popups)
                window.draw(popup.text);
            drawHud(window, font, session, getBestScore(highScores));
        }

        switch (state)
        {
        case GameState::MainMenu:
            drawMainMenu(window, font, mainMenuOptions, mainMenuIndex, getBestScore(highScores));
            break;
        case GameState::Instructions:
            drawInstructions(window, font);
            break;
        case GameState::HighScores:
            drawHighScoresScreen(window, font, highScores);
            break;
        case GameState::DifficultySelect:
            drawDifficultyMenu(window, font, difficultyOptions, difficultyIndex);
            break;
        case GameState::Paused:
            drawDarkOverlay(window, 120);
            drawCenteredText(window, font, "PAUSE", 140, 450, sf::Color::Yellow);
            drawCenteredText(window, font, "P / Espace : reprendre     Échap : menu", 45, 600);
            break;
        case GameState::GameOver:
            drawGameOverScreen(window, font, session, highScores);
            break;
        case GameState::Playing:
            break;
        }

        window.display();
    } // Fin de la boucle principale

    return 0;
}
