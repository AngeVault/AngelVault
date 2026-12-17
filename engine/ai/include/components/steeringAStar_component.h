//
// Created by p.pagliazzo on 08/12/2026.
//

#pragma once
#include "components/tableau_deplacement.h"
#include <SFML/System/Vector2.hpp>
#include <queue>
#include "ecs/reflect.h"
#include "ecs/property.h"



struct SteeringAStarComponent
{
    enum Direction
    {
        HAUT = 0,
        GAUCHE = 1,
        BAS = 2,
        DROITE = 3,
        ARRIVER = 4
    };
    struct CaseCalcul
    {
        CaseCalcul(float _distance,float _parcourue,sf::Vector2i _position , Direction d) : distance(_distance) , parcourue(_parcourue), position(_position), direction(d) { resultat = distance+parcourue; };
        float distance;
        float parcourue;
        float resultat;
        sf::Vector2i position;
        Direction direction;
    };
    struct CompareCase {
        bool operator()(const CaseCalcul& a, const CaseCalcul& b) const {
            return a.resultat > b.resultat; // plus grand = plus haute priorité
        }
    };
    bool isActif = true;
    sf::Vector2f m_destination = {0.f,0.f};
    sf::Vector2i m_currentTarget = {-1, -1};
    std::unordered_map<sf::Vector2i, CaseCalcul, Vector2iHash> m_parcoureMap;
    std::priority_queue<CaseCalcul,std::vector<CaseCalcul>, CompareCase> m_priorityQueue;
};
template<>
inline ReflectedComponent reflectComponent<SteeringAStarComponent>(SteeringAStarComponent& rb) {
    return { "SteeringSeekComponent", {
                    { "isActif",       PropertyInfo::Type::Bool, &rb.isActif       },
                    { "m_destination", PropertyInfo::Type::Vec2f, &rb.m_destination }
    } };
}