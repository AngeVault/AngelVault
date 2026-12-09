#pragma once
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
    std::vector<std::string> m_itemsPath;
    std::string m_action;
    bool m_isOpen = false;
public:
    InventoryDrawSystem(sf::RenderTarget& Target, std::string action = "inventaire"): m_target(Target), m_item(), m_background(new sf::RectangleShape()), m_action(action) {
        m_background->setFillColor(sf::Color::Black);
        m_background->setSize({50.f,50.f});
        priority = 15;
    }
    void onUpdate(Registry& registry, float dt) override {
        if (Input::getButtonDown(m_action))
            m_isOpen = !m_isOpen;

        if (!m_isOpen)return;
        sf::View worldView = m_target.getDefaultView();
        int i = 0;
        int j = 0;
        m_target.setView(worldView);
        m_background->setFillColor(sf::Color::Blue);
        m_background->setSize({worldView.getSize().x - 100,worldView.getSize().y - 100});
        m_background->setOrigin({m_background->getSize().x/2,m_background->getSize().y/2});
        m_background->setPosition(worldView.getCenter());
        m_target.draw(*m_background);

        m_background->setOrigin({0,0});
        m_background->setFillColor(sf::Color::Black);
        m_background->setSize({50.f,50.f});
        // registry.view<ItemStack>([&](Entity e, ItemStack& stack) {
        for (i = 0; i < 100 && j<10;){
            i++;
            if (j*(m_background->getGlobalBounds().size.y+60) > worldView.getSize().y)return;
            if (i*(m_background->getGlobalBounds().size.x+60) > worldView.getSize().x){i = 1; j++;}
            m_background->setPosition({i*(m_background->getGlobalBounds().size.x+50), j*(m_background->getGlobalBounds().size.y+60)+100});
            m_target.draw(*m_background);
            // });
        }
    }

};
