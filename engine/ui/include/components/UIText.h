#pragma once
#include "ecs/reflect.h"
#include <SFML/System/Vector2.hpp>


struct UIText {
    std::string text;
    std::string defaultText;
    sf::Vector2f offset;
    float HUDOffset = 0.f;
    bool isHUD = false;
    bool drawAsHUD = false;
};


template<>
inline ReflectedComponent reflectComponent<UIText>(UIText& t) {
    return { "UIText", {
        {"Text", PropertyInfo::Type::String, &t.text },
        {"Offset", PropertyInfo::Type::Vec2f, &t.offset }
    }
    };
}