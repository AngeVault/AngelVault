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
#include "components/wanderZone_component.h"
#include "components/steeringAStar_component.h"
#include "../../physics2d/include/components/collider2d.h"
#include "../../core/include/components/name.h"

#include "systems/steeringWander_system.h"
#include "systems/steering_system.h"
#include "systems/steeringSeek_system.h"
#include "systems/steeringFlee_system.h"
#include "systems/wanderZone_system.h"
#include "systems/steeringAStar_system.h"


#include "../../ai/include/components/tableau_deplacement.h"
#include "../../ai/include/components/steeringAStar_component.h"

static int g_failures = 0;
#define CHECK(cond) do { if (!(cond)) { std::printf("ECHEC ligne %d : %s\n", __LINE__, #cond); ++g_failures; } } while (0)

static Entity makeSteering(Registry& r, sf::Vector2f pos = {}) {
    const Entity e = r.createEntity();
    r.addComponent<Transform2D>(e).setPosition(pos);
    r.addComponent<SteeringComponent>(e);
    r.addComponent<Collider2D>(e);
    return e;
}


int main()
{
    Registry r;
    const Entity mob = makeSteering(r, sf::Vector2f(0, 0));
    const Entity player = makeSteering(r,sf::Vector2f(100, 100));
    const Entity zoneTest = makeSteering(r, sf::Vector2f(50, 50));
    CHECK(r.getComponent<Transform2D>(mob).getPosition() == sf::Vector2f(0, 0));
    SteeringSystem steering;
    SteeringSeekSystem steeringSeek;
    WanderZoneSystem wanderZone;
    r.addComponent<WanderZoneComponent>(zoneTest);
    r.addComponent<NameComponent>(zoneTest).name = " test ";
    r.addComponent<SteeringSeekComponent>(mob);
    r.getComponent<SteeringSeekComponent>(mob).positionCible = r.getComponent<Transform2D>(player).getPosition();
    steering.onUpdate(r, 0.5f);
    steeringSeek.onUpdate(r,0.5f);
    CHECK(static_cast<int>( atan2f(r.getComponent<SteeringComponent>(mob).direction.y, r.getComponent<SteeringComponent>(mob).direction.x )* (180.f/3.14156f)) == 45);
    wanderZone.onUpdate(r, 0.5f);
    CHECK(WanderZoneComponent::zones.size() == 1);
    CHECK(WanderZoneComponent::zones.at(" test ") == zoneTest);
    TableauDeplacement tableauDeplacement;
    tableauDeplacement.m_Taille = sf::Vector2f(10,10);
    std::cout << tableauDeplacement.getPosition(sf::Vector2f( 700,512)).x << tableauDeplacement.getPosition(sf::Vector2f( -130,97)).y << std::endl;
    CHECK(tableauDeplacement.getPosition(sf::Vector2f( -130,97)) == sf::Vector2i(0,2) );
    SteeringAStarComponent steeringAStar;
    SteeringAStarComponent::CaseCalcul case_calcul(100.0f, 0.0f, sf::Vector2i(0,0), SteeringAStarComponent::BAS);
    SteeringAStarComponent::CaseCalcul case_calcul2(90.0f, 0.0f, sf::Vector2i(0,0), SteeringAStarComponent::BAS);
    steeringAStar.m_priorityQueue.push(case_calcul);
    steeringAStar.m_priorityQueue.push(case_calcul2);
    CHECK(steeringAStar.m_priorityQueue.top().resultat == 90);


    const Entity map = r.createEntity();
    r.addComponent<TableauDeplacement>(map);
    TableauDeplacement& tableauDeplacement2 = r.getComponent<TableauDeplacement>(map);
    tableauDeplacement2.m_Taille = sf::Vector2f(3,3);
    tableauDeplacement2.m_TailleTile = sf::Vector2f(128,64);
    tableauDeplacement2.initTableauDeplacement();
    CHECK(tableauDeplacement2.m_TableauDeplacementMap[sf::Vector2i(0,0)].gauche == false);
    CHECK(tableauDeplacement2.m_TableauDeplacementMap[sf::Vector2i(1,1)].gauche == true);
    CHECK(tableauDeplacement2.m_TableauDeplacementMap[sf::Vector2i(3,3)].bas == false);


    SteeringAStarSystem steeringAStarSystem;
    const Entity mobAStar = makeSteering(r, sf::Vector2f(0, 30));
    r.addComponent<SteeringAStarComponent>(mobAStar);
    SteeringAStarComponent& steeringAStarComponent = r.getComponent<SteeringAStarComponent>(mobAStar);
    steeringAStarComponent.m_destination = sf::Vector2f(-135.6,96.5);
    steeringAStarSystem.onUpdate(r, 0.5f);



}