//
// Created by p.pagliazzo on 30/11/2026.
//

#pragma once
#include "ecs/property.h"
#include "ecs/reflect.h"
#include "ecs/entity.h"
#include <unordered_map>
#include <string>

struct WanderZoneComponent
{
    bool x = 1;
    inline static std::unordered_map<std::string, Entity> zones;
};
template<>
inline ReflectedComponent reflectComponent<WanderZoneComponent>(WanderZoneComponent& rb) {
    return { "WanderZoneComponent", {
            { "x", PropertyInfo::Type::Bool, &rb.x }
    } };
}