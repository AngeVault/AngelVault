#pragma once
#include "components/dont_destroy.h"
#include "ecs/system.h"
#include "components/inventory.h"
#include "ecs/entity.h"
#include "input/input.h"
#include "input/input_manager.h"
#include "SFML/Graphics.hpp"


class InventoryDrawSystem : public ISystem
{
private:
    sf::RenderTarget& m_target;
    sf::Sprite* m_item;
    sf::RectangleShape* m_background;
    sf::Text* m_itemNumbers;
    std::vector<std::string> m_itemsPath;
    std::string m_action;
    bool m_isOpen = false;
public:
    InventoryDrawSystem(sf::RenderTarget& Target, Game& game, std::string action = "inventaire")
        : m_target(Target), m_item(), m_background(new sf::RectangleShape()), m_itemNumbers(new sf::Text(game.font())), m_action(action) {
        m_background->setFillColor(sf::Color::Black);
        m_background->setSize({50.f,50.f});
        m_itemNumbers->setFillColor(sf::Color::Black);
        m_itemNumbers->setCharacterSize(50);
        priority = 15;
    }
    void onUpdate(Registry& registry, float dt) override {
        if (Input::getButtonDown(m_action))
            m_isOpen = !m_isOpen;

        if (!m_isOpen)return;
        sf::View worldView = m_target.getDefaultView();
        int i = 0;
        int j = 0;
        int slot = 0;
        m_target.setView(worldView);
        m_background->setFillColor(sf::Color::Yellow);
        m_background->setSize({worldView.getSize().x - 200,worldView.getSize().y - 200});
        m_background->setOrigin({m_background->getSize().x/2,m_background->getSize().y/2});
        m_background->setPosition(worldView.getCenter());
        m_target.draw(*m_background);

        m_background->setOrigin({0,0});
        m_background->setFillColor(sf::Color::Black);
        m_background->setSize({50.f,50.f});
        registry.view<Inventory, DontDestroy>([&](Entity e, Inventory& stack, DontDestroy& player) {
            for (i = 0; i < 100 && j<10;){
                i++;
                if (slot++==stack.capacity)break;
                if (i*(m_background->getGlobalBounds().size.x+60)+200 > worldView.getSize().x){i = 1; j++;}
                if (j*(m_background->getGlobalBounds().size.y+130) > worldView.getSize().y)break;
                m_background->setPosition({i*(m_background->getGlobalBounds().size.x+50)+130, j*(m_background->getGlobalBounds().size.y+60)+230});
                m_target.draw(*m_background);
            }
            i = 0;
            j = 0;
            slot = 0;
            m_background->setFillColor(sf::Color::White);
            for (const ItemStack& s : stack.stacks)
            {
                i++;
                if (slot++==stack.capacity)break;
                if (i*(m_background->getGlobalBounds().size.x+60)+200 > worldView.getSize().x){i = 1; j++;}
                if (j*(m_background->getGlobalBounds().size.y+130) > worldView.getSize().y)return;
                m_itemNumbers->setString(std::to_string(s.count));
                m_itemNumbers->setPosition({i*(m_background->getGlobalBounds().size.x+50)+170, j*(m_background->getGlobalBounds().size.y+60)+245});
                m_background->setPosition({i*(m_background->getGlobalBounds().size.x+50)+140, j*(m_background->getGlobalBounds().size.y+60)+240});
                m_target.draw(*m_background);
                m_target.draw(*m_itemNumbers);
            }
        });
    }
};
