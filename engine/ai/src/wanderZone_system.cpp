//
// Created by p.pagliazzo on 02/12/2026.
//

#include "../include/systems/wanderZone_system.h"

#include <iostream>
#include <ostream>

#include "../../physics2d/include/components/collider2d.h"
#include "ecs/entity.h"
#include "components/name.h"
#include "components/transform2d.h"
#include "components/wanderZone_component.h"

void WanderZoneSystem::onStart(Registry& registry)
{
    ISystem::onStart(registry);
}

void WanderZoneSystem::onUpdate(Registry& registry, float dt)
{
    timeractual += dt;
    if (timeractual > timer)
    {
        timeractual = 0;
        WanderZoneComponent::zones.clear();
        registry.view<WanderZoneComponent, NameComponent>([&](Entity e, WanderZoneComponent& wanderZoneComponent, NameComponent& nameComponent)
        {
            if (!registry.hasComponent<Collider2D>(e) && !registry.hasComponent<Transform2D>(e)) std::cerr << "wander zone ne peut pas etre  sur une Entity qui na pas de collider et de transphorme" << std::endl;
            WanderZoneComponent::zones.insert({nameComponent.name, e});
        });
    }
}
