//
// Created by p.pagliazzo on 30/11/2026.
//

#pragma once
#include "ecs/property.h"

struct WanderZoneComponent
{
    bool x = 1;
};
template<>
inline ReflectedComponent reflectComponent<WanderZoneComponent>(WanderZoneComponent& rb) {
    return { "WanderZoneComponent", {
            { "x", PropertyInfo::Type::Bool, &rb.x }
    } };
}