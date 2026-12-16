#pragma once
#include "ecs/system.h"
#include "ecs/registry.h"
#include "components/transform2d.h"
#include "components/geometry.h"
#include "utils/loose_file_loader.h"
#include "utils/ysort_queue.h"
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <vector>

#include "components/dont_destroy.h"

// Dessine les entités (Transform2D + Geometry), triées par calque (Geometry::layer) puis par Y :
// sur un même calque, ce qui est plus bas à l'écran (les « pieds ») passe devant.
// Les tiles « tri en Y » des tilemaps (YSortQueue) sont mélangées à ce tri.
class RenderSystem : public ISystem {
public:
    explicit RenderSystem(sf::RenderTarget& target, LooseFileLoader& textureLoader) : m_target(target), m_textureLoader(textureLoader) {
        priority = 10; // s'exécute en dernier, après physique et script
        ++YSortQueue::of(m_target).consumers;
        m_shaderLoaded = m_transparencyShader.loadFromFile("shaders/transparency.frag", sf::Shader::Type::Fragment);
    }
    ~RenderSystem() override { --YSortQueue::of(m_target).consumers; }

    // Point de tri d'une entité : le bas de sa forme (ses pieds), dans le monde
    static float sortY(const Transform2D& t, const Geometry& g) {
        float bottom = 0.f;
        std::visit([&](const auto& d) {
            using T = std::decay_t<decltype(d)>;
            if constexpr (std::is_same_v<T, Geometry::SpriteData>) bottom = d.rect.size.y * 0.5f;
            else if constexpr (std::is_same_v<T, Geometry::BoxData>) bottom = d.halfSize.y;
            else if constexpr (std::is_same_v<T, Geometry::CircleData>) bottom = d.radius;
            else for (const sf::Vector2f& p : d.points) bottom = std::max(bottom, p.y);
        }, g.data);
        return t.getPosition().y + bottom * std::abs(t.getScale().y);
    }

    // rectangle de la forme avant le Transform2D (contour compris)
    static sf::FloatRect localBounds(const Geometry& g) {
        return std::visit([](const auto& d) -> sf::FloatRect {
            using T = std::decay_t<decltype(d)>;
            if constexpr (std::is_same_v<T, Geometry::SpriteData>) {
                const sf::Vector2f size(float(std::abs(d.rect.size.x)), float(std::abs(d.rect.size.y)));
                return { -size * 0.5f, size };
            } else {
                sf::FloatRect r;
                if constexpr (std::is_same_v<T, Geometry::BoxData>) r = { -d.halfSize, d.halfSize * 2.f };
                else if constexpr (std::is_same_v<T, Geometry::CircleData>) r = { { -d.radius, -d.radius }, { 2.f * d.radius, 2.f * d.radius } };
                else {
                    if (d.points.empty()) return {};
                    sf::Vector2f mn = d.points[0], mx = d.points[0];
                    for (const sf::Vector2f& p : d.points) {
                        mn = { std::min(mn.x, p.x), std::min(mn.y, p.y) };
                        mx = { std::max(mx.x, p.x), std::max(mx.y, p.y) };
                    }
                    r = { mn, mx - mn };
                }
                const float o = std::abs(d.style.outlineThickness);
                return { r.position - sf::Vector2f{ o, o }, r.size + sf::Vector2f{ 2.f * o, 2.f * o } };
            }
        }, g.data);
    }

    void onUpdate(Registry& registry, float) override {
        const sf::FloatRect visible = viewBounds();
        m_drawList.clear();
        m_hasPlayer = false;
        registry.view<Transform2D, Geometry>([&](Entity e, Transform2D& t, Geometry& g) {
            const sf::Transform tf = t.getLocalMatrix();
            if (!tf.transformRect(localBounds(g)).findIntersection(visible) && !g.isHUD) return;   // hors champ
            m_drawList.push_back({ g.layer, sortY(t, g), &g, tf, nullptr });
            if (registry.hasComponent<DontDestroy>(e) && registry.getComponent<DontDestroy>(e).key == "Player") {
                m_hasPlayer = true;
                m_playerLayer = g.layer;
                m_playerY = m_drawList.back().y;
                m_transparencyShader.setUniform("playerPos", sf::Vector2f(m_target.mapCoordsToPixel(t.getPosition())));
                m_transparencyShader.setUniform("screenSize", sf::Vector2f(m_target.getSize()));
            }
        });

        // Tiles « tri en Y » déposées par le TilemapRenderSystem (arbres, murs...)
        YSortQueue& queue = YSortQueue::of(m_target);
        for (const YSortQueue::Item& item : queue.items)
            m_drawList.push_back({ YSortQueue::kEntityLayer, item.y, nullptr, sf::Transform::Identity, &item.sprite });

        std::stable_sort(m_drawList.begin(), m_drawList.end(), [](const Entry& a, const Entry& b) {
            return (a.layer != b.layer ? a.layer < b.layer : a.y < b.y);
        });

        for (const Entry& entry : m_drawList) {
            sf::RenderStates states = sf::RenderStates::Default;
            const bool fade = fades() && !(entry.geo && entry.geo->isHUD) && (entry.layer > m_playerLayer || (entry.layer == m_playerLayer && entry.y > m_playerY));
            if (fade) {
                states.shader = &m_transparencyShader;
                m_transparencyShader.setUniform("textured", !entry.geo || textured(*entry.geo));
            }
            if (entry.tile) { m_target.draw(*entry.tile, states); continue; }
            const sf::View worldView = m_target.getView();
            if (entry.geo->isHUD) m_target.setView(m_target.getDefaultView());
            std::visit([&](const auto& d) { drawShape(d, entry.transform, states); }, entry.geo->data);
            if (entry.geo->isHUD) m_target.setView(worldView);
        }
        // le layer supérieur (plafond) est toujours devant le joueur
        if (fades()) m_transparencyShader.setUniform("textured", true);
        for (const auto& overlay : queue.overlays) overlay(fades() ? &m_transparencyShader : nullptr);
        queue.items.clear();
        queue.overlays.clear();
    }

private:
    struct Entry { int layer; float y; const Geometry* geo; sf::Transform transform; const sf::Sprite* tile; };

    bool fades() const { return m_shaderLoaded && m_hasPlayer; }

    // sans texture, le shader ne garde que la couleur de la forme
    static bool textured(const Geometry& g) {
        return std::visit([](const auto& d) {
            if constexpr (std::is_same_v<std::decay_t<decltype(d)>, Geometry::SpriteData>) return true;
            else return !d.style.textureId.empty();
        }, g.data);
    }

    // zone vue par la caméra, dans le monde (rotation comprise)
    sf::FloatRect viewBounds() const {
        return m_target.getView().getInverseTransform().transformRect({ { -1.f, -1.f }, { 2.f, 2.f } });
    }

    void applyStyle(sf::Shape& shape, const Geometry::ShapeStyle& style) {
        shape.setFillColor(style.fillColor);
        shape.setOutlineColor(style.outlineColor);
        shape.setOutlineThickness(style.outlineThickness);
        // resetRect : la forme est partagée, le rect doit suivre la texture de chaque entité
        if (style.textureId.empty()) shape.setTexture(nullptr);
        else shape.setTexture(&m_textureLoader.loadTexture(style.textureId), true);
    }

    void drawShape(const Geometry::SpriteData& d, const sf::Transform& tf, sf::RenderStates states) {
        states.transform = tf;
        m_sprite.setTexture(m_textureLoader.loadTexture(d.textureId));
        m_sprite.setTextureRect(d.rect);
        m_sprite.setColor(d.tint);
        m_sprite.setOrigin({ d.rect.size.x / 2.f, d.rect.size.y / 2.f });
        m_target.draw(m_sprite, states);
    }

    void drawShape(const Geometry::BoxData& d, const sf::Transform& tf, sf::RenderStates states) {
        states.transform = tf;
        m_rect.setSize(d.halfSize * 2.f);
        m_rect.setOrigin(d.halfSize);
        applyStyle(m_rect, d.style);
        m_target.draw(m_rect, states);
    }

    void drawShape(const Geometry::CircleData& d, const sf::Transform& tf, sf::RenderStates states) {
        states.transform = tf;
        m_circle.setRadius(d.radius);
        m_circle.setOrigin({ d.radius, d.radius });
        applyStyle(m_circle, d.style);
        m_target.draw(m_circle, states);
    }

    void drawShape(const Geometry::PolygonData& d, const sf::Transform& tf, sf::RenderStates states) {
        states.transform = tf;
        if (d.points.size() < 3) return;
        m_polygon.setPointCount(d.points.size());
        for (std::size_t i = 0; i < d.points.size(); ++i) m_polygon.setPoint(i, d.points[i]);
        applyStyle(m_polygon, d.style);
        m_target.draw(m_polygon, states);
    }

    sf::RenderTarget& m_target;
    LooseFileLoader& m_textureLoader;
    std::vector<Entry> m_drawList;   // gardée d'une frame à l'autre

    // formes réutilisées pour toutes les entités
    sf::Texture m_dummyTexture;
    sf::Sprite m_sprite{ m_dummyTexture };
    sf::RectangleShape m_rect;
    sf::CircleShape m_circle;
    sf::ConvexShape m_polygon;

    sf::Shader m_transparencyShader;
    bool m_shaderLoaded = false;

    // copiés : les entrées de m_drawList bougent au tri
    bool m_hasPlayer = false;
    int m_playerLayer = 0;
    float m_playerY = 0.f;
};
