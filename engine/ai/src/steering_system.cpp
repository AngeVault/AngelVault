//
// Created by p.pagliazzo on 09/11/2026.
//

#include "systems/steering_system.h"
#include "components/steering_component.h"
#include "ecs/entity.h"
#include "ecs/registry.h"
#include "components/transform2d.h"
#include <iostream>


void SteeringSystem::onStart(Registry& registry)
{

}

void SteeringSystem::onUpdate(Registry& registry, float dt)
{

    registry.view<SteeringComponent>([&](Entity e, SteeringComponent& steeringComponent)
    {
        if (registry.hasComponent<Transform2D>(e))
        {
            float len2 = steeringComponent.direction.x * steeringComponent.direction.x + steeringComponent.direction.y * steeringComponent.direction.y;

            if (std::abs(len2 - 1.f) < 0.01f || (len2 < 0.001f))
            {
                steeringComponent.direction = {0.f, 0.f};
                steeringComponent.rapidite = 0.f;
            } else {
                steeringComponent.direction = {0.f, 0.f};
                steeringComponent.rapidite = 0.f;
                std::cerr << "[Steering] le composent steering a une valeur de invalides dans direction" << std::endl;
            }
        }else
        {
            std::cerr << "[Steering] le composent steering ne peut etre mis sur une entity qui na pas de transphorme2d" << std::endl;
        }
    });
}
