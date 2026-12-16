//
// Created by p.pagliazzo on 01/12/2026.
//

#pragma once
#include "ecs/system.h"
#include "ecs/registry.h"


class SteeringWanderSystem : public ISystem
{
public:
    SteeringWanderSystem(){priority = 7;};
    void onStart(Registry& registry) override;
    void onUpdate(Registry& registry, float dt) override;
private:
};

