//
// Created by p.pagliazzo on 01/12/2026.
//
#include "../include/systems/steeringWander_system.h"
#include "ecs/entity.h"
#include "components/name.h"
#include "components/steering_component.h"
#include "components/steeringWander_component.h"
#include "components/steeringSeek_component.h"
#include "components/steeringAStar_component.h"
#include "components/transform2d.h"
#include "../../physics2d/include/components/collider2d.h"
#include "components/wanderZone_component.h"
#include "ecs/registry.h"
#include "SFML/Graphics/Shape.hpp"
#include <random>


bool pointInShape(const sf::Vector2f& point,const Collider2D& collider2D,const Transform2D& transform2D)
{
    sf::Vector2f position = transform2D.getPosition();

    switch (collider2D.type())
    {
    case Collider2D::ShapeType::Box:
        {
            Collider2D::Box shape = std::get<Collider2D::Box>(collider2D.shape);
            if (point.x > position.x - shape.halfSize.x + collider2D.offset.x && point.x < position.x + shape.halfSize.x + collider2D.offset.x &&
                point.y > position.y - shape.halfSize.y +collider2D.offset.y && point.y < position.y + shape.halfSize.y + collider2D.offset.y )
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
            if ( sqrtf(((position.x + collider2D.offset.x)*(position.x+ collider2D.offset.x)) + ((position.y+ collider2D.offset.y)*(position.y + collider2D.offset.y))) < shape.radius)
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

sf::Vector2f randompointInShape(const Collider2D& collider2D,const Transform2D& transform2D)
{
    sf::Vector2f position {0,0};

    switch (collider2D.type())
    {
    case Collider2D::ShapeType::Box:
        {
            Collider2D::Box shape = std::get<Collider2D::Box>(collider2D.shape);
            do
            {
                position.x = (rand()%static_cast<int>((shape.halfSize.x*2)+1)) + transform2D.getPosition().x - shape.halfSize.x + collider2D.offset.x;
                position.y = (rand()%static_cast<int>((shape.halfSize.y*2)+1)) + transform2D.getPosition().y - shape.halfSize.y + collider2D.offset.x;
            }
            while (!pointInShape(position,collider2D,transform2D));
            return position;
        }
    case Collider2D::ShapeType::Circle:
        {
            Collider2D::Circle shape = std::get<Collider2D::Circle>(collider2D.shape);
            do
            {
                position.x = rand()%static_cast<int>((shape.radius*2)+1) + transform2D.getPosition().x;
                position.y = rand()%static_cast<int>((shape.radius*2)+1) + transform2D.getPosition().y;
            }
            while (!pointInShape(position,collider2D,transform2D));
            return position;
        }
    case Collider2D::ShapeType::Ellipse:
        {
            return position;
        }
    case Collider2D::ShapeType::Capsule:
        {
            return position;
        }
    case Collider2D::ShapeType::Polygon:
        {
            return position;
        }
    }
    return position;;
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
            std::unordered_map<std::string, Entity>::iterator found = WanderZoneComponent::zones.find(steeringWanderComponent.nameZone);
            if (found != WanderZoneComponent::zones.end())
            {
                const Collider2D& collider2D = registry.getComponent<Collider2D>(found->second);
                const Transform2D& transform2D = registry.getComponent<Transform2D>(found->second);
                if (registry.hasComponent<SteeringAStarComponent>(e))
                {
                    if (steeringWanderComponent.lockable)
                    {
                        if (!pointInShape(steeringSeekComponent.positionCible, collider2D, transform2D))
                        {
                            steeringSeekComponent.isActif = false;
                        }
                    }
                    auto& AStar = registry.getComponent<SteeringAStarComponent>(e);
                    if (AStar.isActif == false)
                    {
                        AStar.m_destination = randompointInShape(collider2D,transform2D);
                        AStar.isActif = true;
                    }
                }else if (steeringSeekComponent.isActif)
                {
                    if (steeringWanderComponent.lockable)
                    {
                        if (!pointInShape(steeringSeekComponent.positionCible, collider2D, transform2D))
                        {
                            steeringSeekComponent.positionCible = randompointInShape(collider2D,transform2D);
                        }
                    }
                }
                else
                {
                    steeringSeekComponent.isActif = true;
                    steeringSeekComponent.positionCible = randompointInShape(collider2D,transform2D); // emplacement aléatoire dans se collideur
                }
            }
        }
    });
}

