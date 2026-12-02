//
// Created by p.pagliazzo on 01/12/2026.
//
#include "../include/systems/steeringWander_system.h"
#include "ecs/entity.h"
#include "components/name.h"
#include "components/steering_component.h"
#include "components/steeringWander_component.h"
#include "components/steeringSeek_component.h"
#include "components/transform2d.h"
#include "../../physics2d/include/components/collider2d.h"
#include "components/wanderZone_component.h"
#include "ecs/registry.h"
#include "SFML/Graphics/Shape.hpp"


bool pointInShape(const sf::Vector2f& point,const Collider2D& collider2D,const Transform2D& transform2D)
{
    sf::Vector2f position = transform2D.getPosition();

    switch (collider2D.type())
    {
    case Collider2D::ShapeType::Box:
        {
            Collider2D::Box shape = std::get<Collider2D::Box>(collider2D.shape);
            if (point.x > position.x - shape.halfSize.x && point.x < position.x + shape.halfSize.x &&
                point.y > position.y - shape.halfSize.y && point.y < position.y + shape.halfSize.y )
            {
                return true;
            }
            else
            {
                return false;
            }
            break;
        }
    case Collider2D::ShapeType::Circle:
        {
            Collider2D::Circle shape = std::get<Collider2D::Circle>(collider2D.shape);
            if ( sqrtf((position.x*position.x) + (position.y*position.y)) < shape.radius)
            {
                return true;
            }
            else
            {
                return false;
            }
            break;
        }
    case Collider2D::ShapeType::Ellipse:
        {
            if (true)
            {
                return true;
            }
            else
            {
                return false;
            }
            break;
        }
    case Collider2D::ShapeType::Capsule:
        {
            if (true)
            {
                return true;
            }
            else
            {
                return false;
            }
            break;
        }
    case Collider2D::ShapeType::Polygon:
        {
            if (true)
            {
                return true;
            }
            else
            {
                return false;
            }
            break;
        }
    }
    return false;
}





void SteeringWanderSystem::onStart(Registry& registry)
{

}

void SteeringWanderSystem::onUpdate(Registry& registry, float dt)
{
    registry.view<SteeringWanderComponent, SteeringComponent, SteeringSeekComponent>([&](Entity e, SteeringWanderComponent& steeringWanderComponent, SteeringComponent& steeringComponent, SteeringSeekComponent& steeringSeekComponent)
    {
        if (steeringWanderComponent.isActif)
        {
            registry.view<NameComponent, WanderZoneComponent, Transform2D, Collider2D>([&](Entity i, NameComponent& nameComponent, WanderZoneComponent& wanderZoneComponent, Transform2D& transform2D, Collider2D& collider2D)
            {
                if (nameComponent.name == steeringWanderComponent.nameZone)
                {
                    bool erreur = false;
                    if (steeringSeekComponent.isActif)
                    {
                        if (steeringWanderComponent.lockable)
                        {
                            if (pointInShape(steeringSeekComponent.positionCible, collider2D, transform2D))
                            {
                                steeringSeekComponent.positionCible = sf::Vector2f(0,0);
                            }
                        }
                    }
                    else
                    {
                        steeringSeekComponent.isActif = true;
                        steeringSeekComponent.positionCible = sf::Vector2f(0,0); // emplacement aléatoire dans se collideur
                    }
                };
            });
        }
    });
}

