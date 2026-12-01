#include "render/post_process.h"

#include <SFML/Graphics/Sprite.hpp>
#include <SFML/Graphics/View.hpp>
#include <SFML/System/Time.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <regex>
#include <sstream>

namespace {
// indépendant de la locale : qt met le séparateur décimal en virgule et std::stof lit alors "0.9" comme 0
bool toFloat(const std::string& s, float& out) {
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && end != s.data();
}
// uniform <type> <nom>;
const std::regex kUniform(R"(uniform\s+\w+\s+(\w+)\s*;)");
// uniform float <nom>; // @param <défaut> <min> <max>
const std::regex kParam(R"(uniform\s+float\s+(\w+)\s*;\s*//\s*@param\s+(\S+)\s+(\S+)\s+(\S+))");

bool readText(const std::string& utf8Path, std::string& out) {
    std::ifstream in(std::filesystem::path(std::u8string(utf8Path.begin(), utf8Path.end())), std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
} // namespace

std::vector<PostProcess::Param> PostProcess::parseParams(const std::string& source) {
    std::vector<Param> params;
    std::istringstream in(source);
    std::string line;
    std::smatch m;
    while (std::getline(in, line)) {
        if (!std::regex_search(line, m, kParam)) continue;
        Param p{ m[1].str() };
        if (!toFloat(m[2].str(), p.value) || !toFloat(m[3].str(), p.min) || !toFloat(m[4].str(), p.max)) continue;   // nombre illisible : réglage ignoré
        if (p.max > p.min) params.push_back(p);
    }
    return params;
}

bool PostProcess::load(const std::string& fragPath, std::string* error) {
    clear();
    if (fragPath.empty()) return true;
    std::string source;
    if (!readText(fragPath, source)) {
        if (error) *error = "shader introuvable : " + fragPath;
        return false;
    }
    if (!sf::Shader::isAvailable()) {
        if (error) *error = "shaders non supportés par la carte graphique";
        return false;
    }
    sf::Shader shader;
    if (!shader.loadFromMemory(source, sf::Shader::Type::Fragment)) {
        if (error) *error = "shader invalide : " + fragPath;
        return false;
    }
    m_shader.emplace(std::move(shader));
    m_params = parseParams(source);
    for (auto it = std::sregex_iterator(source.begin(), source.end(), kUniform); it != std::sregex_iterator(); ++it)
        m_uniforms.insert((*it)[1].str());
    m_clock.restart();
    return true;
}

void PostProcess::clear() {
    m_shader.reset();
    m_params.clear();
    m_uniforms.clear();
}

void PostProcess::setParams(const std::map<std::string, float>& values) {
    for (Param& p : m_params)
        if (auto it = values.find(p.name); it != values.end()) p.value = it->second;
}

void PostProcess::draw(const sf::Texture& source, sf::RenderTarget& target) {
    // l'image entière en pixels, pas getDefaultView() : elle garde la taille de création de la fenêtre
    const sf::Vector2u size = target.getSize();
    target.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, sf::Vector2f(size))));
    sf::Sprite sprite(source);
    const sf::Vector2f src(source.getSize());
    const float scale = std::min(size.x / src.x, size.y / src.y);
    sprite.setScale({ scale, scale });
    sprite.setPosition({ std::round((size.x - src.x * scale) / 2.f), std::round((size.y - src.y * scale) / 2.f) });

    if (!m_shader) {
        target.draw(sprite);
        return;
    }
    sf::Shader& shader = *m_shader;
    if (m_uniforms.count("frame")) shader.setUniform("frame", sf::Shader::CurrentTexture);
    if (m_uniforms.count("resolution")) shader.setUniform("resolution", sf::Vector2f(source.getSize()));
    if (m_uniforms.count("time")) shader.setUniform("time", m_clock.getElapsedTime().asSeconds());
    for (const Param& p : m_params) shader.setUniform(p.name, p.value);
    target.draw(sprite, &shader);
}
