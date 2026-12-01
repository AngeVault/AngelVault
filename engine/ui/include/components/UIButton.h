#pragma once
#include "ecs/reflect.h"


struct UIButton {
    sf::Color clickedColor = sf::Color(255, 255, 255, 200);
    sf::Color defaultColor = sf::Color(255, 255, 255, 255);
    bool isTrigered = false;
    bool triggerEvent = false;
    bool colorLoaded = false;
    void Render(Registry& registry, sf::RenderWindow& window);
};

template<>
inline ReflectedComponent reflectComponent<UIButton>(UIButton& b) {
    return { "UIButton", {
        // {"clickedColor", PropertyInfo::Type::Color, &b.clickedColor },
        }
    };
}