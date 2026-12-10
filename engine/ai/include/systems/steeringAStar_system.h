//
// Created by p.pagliazzo on 09/12/2026.
//

#pragma once

#include "ecs/system.h"


class SteeringAStarSystem : public ISystem
{
public:
    SteeringAStarSystem(){priority = 8;}
    void onStart(Registry& registry) override;
    void onUpdate(Registry& registry, float dt) override;
private:
};