#include "game_loop.h"
#include "systems/camera_system.h"
#include "systems/render_system.h"
#include "systems/tilemap_render_system.h"
#include "systems/day_night_system.h"
#include "systems/render_collision_system.h"
#include "systems/force_debug_system.h"
#include "systems/steering_system.h"
#include "systems/steeringSeek_system.h"
#include "systems/steeringFlee_system.h"
#include "systems/steeringWander_system.h"
#include "systems/steeringAStar_system.h"
#include "systems/wanderZone_system.h"
#include "system/UI.h"
#include "system/dialog_system.h"
#include "systems/sprite_animation_system.h"
#include "game_systems.h"

#include <algorithm>
#include <filesystem>
#include <iostream>

Game::Game() : Game({ 1920u, 1080u }, "AngeVault") {}

Game::Game(sf::Vector2u size, const std::string& title, const GameSettings& settings)
    : m_size(size), m_title(title), m_settings(settings) {
    CameraSystem::setReferenceSize(size);   // taille du .angproj : même image et même hud en plein écran
    m_ownWindow.emplace();
    m_window = &*m_ownWindow;
    createWindow(settings);
    init();
}

Game::Game(sf::RenderWindow& target) : m_window(&target) {
    init();
}

Game::~Game() {
    if (InputManager::current() == &m_input) InputManager::setCurrent(nullptr);
    if (SoundManager::current() == &m_sounds) SoundManager::setCurrent(nullptr);
}

void Game::init() {
    InputManager::setCurrent(&m_input);   // Input::getAxis(...) lit ce Game
    m_audio.init();                       // sans carte son le jeu tourne muet
    SoundManager::setCurrent(&m_sounds);
    syncScene();                          // taille valide dès onStart
    m_systems.addSystem<TilemapRenderSystem>(m_scene, m_textureLoader);   // cartes (composant Tilemap), sous les entités
    m_systems.addSystem<SpriteAnimationSystem>();
    m_systems.addSystem<RenderSystem>(m_scene, m_textureLoader);
    m_systems.addSystem<DayNightSystem>(m_scene);   // composant DayNightCycle : heure + teinte de l'écran
    m_systems.addSystem<RenderCollisionSystem>(m_scene);
    m_systems.addSystem<ForceDebugSystem>(m_scene);
    m_systems.addSystem<WanderZoneSystem>();
    m_systems.addSystem<SteeringSystem>();
    m_systems.addSystem<SteeringSeekSystem>();
    m_systems.addSystem<SteeringFleeSystem>();
    m_systems.addSystem<SteeringWanderSystem>();
    m_systems.addSystem<SteeringAStarSystem>();
    m_systems.addSystem<SystemUI>(m_scene, *this, *m_window);   // boutons et texte (UIButton + UIText)
    // Systèmes de jeu du projet (REGISTER_SYSTEM, dossier systems/ du projet)
    for (const GameSystemInfo& info : GameSystemRegistry::get().all()) m_systems.add(info.create(*this, m_scene));
    m_systems.start(m_registry);
}

void Game::applySystemSettings(const std::map<std::string, bool>& enabledByName) {
    for (const auto& [name, enabled] : enabledByName) m_systems.setEnabled(name, enabled);
}

void Game::setAssetDir(const std::string& dir) {
    m_assetDir = dir;
    m_textureLoader.setBaseDir(dir);
    loadPostProcess();   // le chemin du shader est relatif au projet
    loadFont();
    loadSounds();
}

void Game::applySettings(const GameSettings& settings) {
    if (m_ownWindow) {   // embarqué : la fenêtre est à l'hôte
        if (settings.fullscreen != m_settings.fullscreen)
            createWindow(settings);
        else
            applyFrameRate(settings);
    }
    const bool newShader = settings.shader != m_settings.shader;
    const bool newFont = settings.font != m_settings.font;
    m_settings = settings;
    if (newFont) loadFont();
    if (newShader) loadPostProcess();
    else m_postProcess.setParams(m_settings.shaderParams);   // curseurs de l'éditeur : pas de recompilation
}

std::string Game::resolve(const std::string& relative) const {
    namespace fs = std::filesystem;
    auto u8 = [](const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); };
    fs::path path = u8(relative);
    if (!path.empty() && path.is_relative()) path = u8(m_assetDir) / path;
    const std::u8string full = path.lexically_normal().generic_u8string();
    return std::string(full.begin(), full.end());
}

void Game::loadPostProcess() {
    std::string error;
    if (!m_postProcess.load(resolve(m_settings.shader), &error)) std::cerr << "[Post-process] " << error << "\n";
    m_postProcess.setParams(m_settings.shaderParams);
}

// même objet : les sf::Text qui pointent dessus suivent
void Game::loadFont() {
    if (m_settings.font.empty()) return;
    const std::string path = resolve(m_settings.font);
    if (!m_font.openFromFile(std::filesystem::path(std::u8string(path.begin(), path.end())))) std::cerr << "[Game] police introuvable : " << path << "\n";
}

// banque facultative : un projet sans sons n'affiche pas d'erreur
void Game::loadSounds() {
    const std::string bank = resolve("assets/sounds.json");
    if (std::filesystem::exists(std::filesystem::path(std::u8string(bank.begin(), bank.end())))) m_sounds.load(bank, m_assetDir);
    else m_sounds.setBank({}, m_assetDir);
}

// recrée dans le même objet : m_window garde son adresse
// pas d'antialiasing ici, il est sur m_scene (la fenêtre ne reçoit qu'une image déjà lissée)
void Game::createWindow(const GameSettings& settings) {
    if (settings.fullscreen)
        m_ownWindow->create(sf::VideoMode::getDesktopMode(), m_title, sf::State::Fullscreen);
    else
        m_ownWindow->create(sf::VideoMode(m_size), m_title, sf::Style::Default, sf::State::Windowed);
    applyFrameRate(settings);
}

// l'image du jeu suit la taille de la fenêtre (widget redimensionné, plein écran) et l'antialiasing
// resize() garde le même objet : les systèmes gardent leur référence
void Game::syncScene() {
    CameraSystem::setWindowSize(m_window->getSize());
    const sf::Vector2u size = CameraSystem::screenSize(*m_window);
    const unsigned aa = std::min(m_settings.antialiasing, sf::RenderTexture::getMaximumAntiAliasingLevel());
    if (m_scene.getSize() == size && m_sceneAA == aa) return;
    sf::ContextSettings context;
    context.antiAliasingLevel = aa;
    if (!m_scene.resize(size, context)) std::cerr << "[Game] impossible de créer l'image du jeu\n";
    m_sceneAA = aa;
}

void Game::applyFrameRate(const GameSettings& settings) {
    // SFML déconseille les deux à la fois : la vsync l'emporte
    m_ownWindow->setVerticalSyncEnabled(settings.vsync);
    m_ownWindow->setFramerateLimit(settings.vsync ? 0 : settings.fpsLimit);
}

void Game::handleEvents() {
    while (const auto event = m_window->pollEvent()) {
        m_input.handleEvent(*event);
        if (event->is<sf::Event::Closed>()) m_isRunning = false;
        if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            if (key->scancode == sf::Keyboard::Scancode::Escape) m_isRunning = false;
    }
}

void Game::tick(float dt) {
    InputManager::setCurrent(&m_input);
    SoundManager::setCurrent(&m_sounds);
    m_input.update();                 // état des actions pour cette frame
    syncScene();
    m_scene.clear(sf::Color::Black);
    m_systems.update(m_registry, dt); // tous les systems, dont RenderSystem
    m_sounds.update(dt);              // libère les sons finis
    m_scene.display();
    m_postProcess.draw(m_scene.getTexture(), *m_window);   // à l'écran, à travers le shader s'il y en a un
    m_registry.flushPendingDestroys();
    m_input.endFrame();               // oublie les « Down / Up » et la molette de cette frame
}

void Game::stop() {
    if (m_stopped) return;
    m_stopped = true;
    m_systems.stop(m_registry);
}

void Game::run() {
    m_clock.restart();
    while (m_isRunning) {
        float dt = m_clock.restart().asSeconds();
        handleEvents();
        m_window->clear(sf::Color::Black);
        tick(dt);
        m_window->display();
    }
    stop();
    std::cout << "[GAME LOOP] Termine.\n";
}
