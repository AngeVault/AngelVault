#include "system/UI.h"

#include "utils/camera_utils.h"
#include "scene/component_serializer.h"
#include  <iostream>
#include <numbers>
#include <optional>

#include "components/UIButton.h"
#include "components/UIText.h"
#include "components/collider2d.h"
#include "components/Dialog.h"
#include "components/dont_destroy.h"
#include "components/geometry.h"
#include "components/map_transition.h"
#include "scene/scene_transition.h"



SystemUI::SystemUI(sf::RenderTarget& renderTarget, Game& game, sf::RenderWindow& window) : m_game(game), m_renderTarget(renderTarget), m_window(window), m_text(new sf::Text(game.font()))
{
    m_text->setCharacterSize(50);
    priority = 13;
}


void SystemUI::onUpdate(Registry &registry, float dt) {
    sf::View worldView = m_renderTarget.getView();
    registry.view<UIButton, Transform2D, Geometry>([&](Entity e, UIButton& ui, Transform2D& transform, Geometry& geo) {
        sf::Vector2f mousePos;
        sf::Vector2f buttonPos = transform.getPosition();
        if (geo.isHUD) {
            mousePos = m_renderTarget.mapPixelToCoords(sf::Mouse::getPosition(m_window));
            buttonPos = m_renderTarget.mapPixelToCoords(sf::Vector2i(transform.getPosition()));
        }
        else {
            mousePos = Camera::screenToWorld(sf::Mouse::getPosition(m_window));
        }
        if (!ui.colorLoaded)
        {
            if (auto data = std::get_if<Geometry::BoxData>(&geo.data))
                ui.defaultColor = data->style.fillColor;
            else if (auto data = std::get_if<Geometry::CircleData>(&geo.data))
                ui.defaultColor = data->style.fillColor;
            else if (auto data = std::get_if<Geometry::CircleData>(&geo.data))
                ui.defaultColor = data->style.fillColor;
            ui.colorLoaded = true;
        }if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left))
            std::cout << "oui" << std::endl;
               if (auto data = std::get_if<Geometry::BoxData>(&geo.data)) {
                   if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) && (ui.isTrigered || mousePos.x < buttonPos.x + data->halfSize.x*2 && mousePos.y < buttonPos.y + data->halfSize.y*2 && mousePos.x+data->halfSize.x*2 > buttonPos.x && mousePos.y+data->halfSize.y*2 > buttonPos.y)) {
                       ui.isTrigered = true;
                       data->style.fillColor = ui.clickedColor;
                   }
                   else if (ui.isTrigered && mousePos.x < buttonPos.x + data->halfSize.x*2 && mousePos.y < buttonPos.y + data->halfSize.y*2 && mousePos.x+data->halfSize.x*2 > buttonPos.x && mousePos.y+data->halfSize.y*2 > buttonPos.y){
                       data->style.fillColor = ui.defaultColor;
                       ui.isTrigered = false;
                       ui.triggerEvent = true;
                   }
                   else
                   {
                       data->style.fillColor = ui.defaultColor;
                       ui.isTrigered = false;
                   }
               }
               else if (auto data = std::get_if<Geometry::CircleData>(&geo.data)) {
                   if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) && (ui.isTrigered || mousePos.x < buttonPos.x + data->radius*2 && mousePos.y < buttonPos.y + data->radius*2 && mousePos.x+data->radius*2 > buttonPos.x && mousePos.y+data->radius*2 > buttonPos.y)) {
                       ui.isTrigered = true;
                       data->style.fillColor = ui.clickedColor;
                   data->style.fillColor.a = 200;
                   }
                   else {
                       data->style.fillColor = ui.defaultColor;
                       ui.isTrigered = false;
                       ui.triggerEvent = true;
                   }
               }
        if (geo.isHUD)m_window.setView(worldView);
               // else if (auto data = std::get_if<Geometry::PolygonData>(&geo.data)) {
               //     if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) && (ui.isTrigered || mousePos.x < buttonPos.x + data->.x*2 && mousePos.y < buttonPos.y + data->halfSize.y*2 && mousePos.x+data->halfSize.x*2 > buttonPos.x && mousePos.y+data->halfSize.y*2 > buttonPos.y)) {
               //         ui.isTrigered = true;
               //         data->style.fillColor.a = 200;
               //     data->style.fillColor.a = 200;
               //     }
               //     else {
               //         data->style.fillColor.a = 255;
               //         ui.isTrigered = false;
               //     }
               // }

       });

    // copie la demande : changeScene détruit le bouton et son MapTransition
    std::optional<std::pair<std::string, std::string>> pending;
    registry.view<MapTransition, UIButton>([&](Entity, MapTransition& transition, UIButton& ui) {
        if (!ui.triggerEvent) return;
        ui.triggerEvent = false;
        if (!pending) pending = {transition.scene, transition.spawn};
    });
    if (pending) {
        const SceneChangeResult r = changeScene(registry, m_game.assetDir(), pending->first, pending->second);
        for (const std::string& w : r.warnings) std::cerr << "[Scene] " << w << "\n";
        if (!r.ok) std::cerr << "[Scene] " << r.error << "\n";
    }

    registry.view<UIText, Transform2D>([&](Entity e, UIText& ui, Transform2D& transform) {

        if (ui.isHUD)m_renderTarget.setView(m_renderTarget.getDefaultView());
        m_text->setString(ui.text);
        if (ui.drawAsHUD) {
            m_renderTarget.setView(worldView);
            if (!ui.isHUD)
            {
                m_text->setPosition({static_cast<float>(worldView.getCenter().x-ui.HUDOffset*static_cast<float>(m_text->getCharacterSize())*0.15), 900});
                m_renderTarget.draw(*m_text);
                m_text->setPosition({0,0});
                ui.drawAsHUD = ui.isHUD;
                return;
            }
        }
        transform.setPosition({transform.getPosition().x+ui.offset.x-(m_text->getGlobalBounds().size.x/2*!ui.drawAsHUD), transform.getPosition().y+ui.offset.y});
        m_renderTarget.draw(*m_text, transform.getLocalMatrix());
        transform.setPosition({transform.getPosition().x-ui.offset.x+(m_text->getGlobalBounds().size.x/2*!ui.drawAsHUD), transform.getPosition().y-ui.offset.y});
        ui.drawAsHUD = ui.isHUD;
        m_renderTarget.setView(worldView);
    });
}

