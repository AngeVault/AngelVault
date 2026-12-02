//
// Created by p.pagliazzo on 01/12/2026.
//
#include "ecs/entity.h"
#include "ecs/registry.h"
#include "components/transform2d.h"
#include "components/steeringWander_component.h"
#include "components/steering_component.h"
#include "components/steeringFlee_component.h"
#include "components/steeringSeek_component.h"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_failures; } } while (0)

static Entity makeSteering(Registry& r, sf::Vector2f pos = {}) {
    const Entity e = r.createEntity();
    r.addComponent<Transform2D>(e).setPosition(pos);
    r.addComponent<SteeringComponent>(e);
    return e;
}


int main()
{
    Registry r;
    const Entity mob = makeSteering(r, sf::Vector2f(0, 0));
    const Entity player = makeSteering(r,sf::Vector2f(100, 100));
    CHECK(r.getComponent<Transform2D>(mob).getPosition(), == sf::Vector2f(0, 0));
}