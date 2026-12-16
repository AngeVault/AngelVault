
#pragma once
#include "ecs/system.h"
#include "ecs/registry.h"

class WanderZoneSystem : public ISystem
{
public:
    WanderZoneSystem(){priority = 3;};
    void onStart(Registry& registry) override;
    void onUpdate(Registry& registry, float dt) override;
private:
    const float timer = 10.f;
    float timeractual = 10.f;
};