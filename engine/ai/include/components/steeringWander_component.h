//
// Created by p.pagliazzo on 10/11/2026.
//

#pragma once
#include <string>
#include "ecs/reflect.h"
#include "ecs/property.h"

struct SteeringWanderComponent
{
    bool isActif = true;
    bool lockable = false;
    std::string nameZone = " ";
};
template<>
inline ReflectedComponent reflectComponent<SteeringWanderComponent>(SteeringWanderComponent& rb) {
    return { "SteeringWanderComponent", {
                    { "isActif",       PropertyInfo::Type::Bool, &rb.isActif       },
                    { "lockable",       PropertyInfo::Type::Bool, &rb.lockable       },
                    { "nameZone", PropertyInfo::Type::String, &rb.nameZone }
    } };
}