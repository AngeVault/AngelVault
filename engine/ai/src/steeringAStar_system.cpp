//
// Created by p.pagliazzo on 09/12/2026.
//

#include "../include/systems/steeringAStar_system.h"
#include "components/steeringAStar_component.h"
#include "components/tableau_deplacement.h"
#include "components/transform2d.h"
#include "components/steeringSeek_component.h"
#include "ecs/entity.h"
#include "components/name.h"
#include "ecs/registry.h"
#include <SFML/System/Vector2.hpp>
#include <cmath>



float GetDistance(sf::Vector2f a, sf::Vector2f b)
{
    float distanceX = abs(a.x - b.x);
    float distanceY = abs(a.y - b.y);
    return std::sqrtf((distanceX * distanceX)+(distanceY * distanceY));
}
float GetDistance(sf::Vector2i a, sf::Vector2i b)
{
    int distanceX = abs(a.x - b.x);
    int distanceY = abs(a.y - b.y);
    return std::sqrt((distanceX * distanceX)+(distanceY * distanceY));
}

void GenerateParcoureMap(sf::Vector2f& positionF,SteeringAStarComponent& steeringAStarComponent, Entity entity, TableauDeplacement& tableauDeplacement, Registry& registry)
{
    steeringAStarComponent.m_parcoureMap.clear();
    while (!steeringAStarComponent.m_priorityQueue.empty())
    {
        steeringAStarComponent.m_priorityQueue.pop();
    }
    sf::Vector2i destination = tableauDeplacement.getPosition(steeringAStarComponent.m_destination);
    sf::Vector2i positionI = tableauDeplacement.getPosition(positionF);
    if (auto it = tableauDeplacement.m_TableauDeplacementMap.find(sf::Vector2i{0,0}); it != tableauDeplacement.m_TableauDeplacementMap.end())
    {

    }
    else
    {
        tableauDeplacement.initTableauDeplacement();
        registry.view<NameComponent >([&](Entity n, NameComponent& nameComponent) {
            if (nameComponent.name == "montagne")
            {
                for (int x = 5; x < 13; ++x)
                {
                    for (int y = 4; y < 13; ++y)
                    {
                        tableauDeplacement.setBlocus(sf::Vector2i{x,y}, false);
                    }
                }
            }

        });
    }
    if (auto it = tableauDeplacement.m_TableauDeplacementMap.find(destination); it != tableauDeplacement.m_TableauDeplacementMap.end())
    {
        CaseAi caseAi = it->second;
        if (!caseAi.blocusType == CaseAi::BlocusType::Vide)
        {
            steeringAStarComponent.isActif = false;
            return;
        }
        steeringAStarComponent.m_parcoureMap.emplace(destination, SteeringAStarComponent::CaseCalcul(GetDistance(destination,positionI), 0.f, destination, SteeringAStarComponent::ARRIVER));
        steeringAStarComponent.m_priorityQueue.push(steeringAStarComponent.m_parcoureMap.find(destination)->second);
        bool trouver = false;
        while (!steeringAStarComponent.m_priorityQueue.empty()&& trouver == false)
        {
            const auto  recherche = steeringAStarComponent.m_priorityQueue.top();
            steeringAStarComponent.m_priorityQueue.pop();

                if (auto it2 = tableauDeplacement.m_TableauDeplacementMap.find(recherche.position); it2 != tableauDeplacement.m_TableauDeplacementMap.end())
                {
                    CaseAi caseAiRecherche = it2->second;
                    sf::Vector2i get = recherche.position;
                    if (caseAiRecherche.bas)
                    {
                        get.y++;
                        if (auto it3 = steeringAStarComponent.m_parcoureMap.find(get); it3 != steeringAStarComponent.m_parcoureMap.end())
                        {}
                        else
                        {
                            steeringAStarComponent.m_parcoureMap.emplace(get, SteeringAStarComponent::CaseCalcul(GetDistance(get,positionI), recherche.parcourue + 1.f , get, SteeringAStarComponent::HAUT));
                            steeringAStarComponent.m_priorityQueue.push(steeringAStarComponent.m_parcoureMap.find(get)->second);
                        }
                        get.y--;
                    }
                    if (caseAiRecherche.haut)
                    {
                        get.y--;
                        if (auto it3 = steeringAStarComponent.m_parcoureMap.find(get); it3 != steeringAStarComponent.m_parcoureMap.end())
                        {}
                        else
                        {
                            steeringAStarComponent.m_parcoureMap.emplace(get, SteeringAStarComponent::CaseCalcul(GetDistance(get,positionI), recherche.parcourue + 1.f, get, SteeringAStarComponent::BAS));
                            steeringAStarComponent.m_priorityQueue.push(steeringAStarComponent.m_parcoureMap.find(get)->second);
                        }
                        get.y++;
                    }
                    if (caseAiRecherche.gauche)
                    {
                        get.x--;
                        if (auto it3 = steeringAStarComponent.m_parcoureMap.find(get); it3 != steeringAStarComponent.m_parcoureMap.end())
                        {}
                        else
                        {
                            steeringAStarComponent.m_parcoureMap.emplace(get, SteeringAStarComponent::CaseCalcul(GetDistance(get,positionI), recherche.parcourue + 1.f, get, SteeringAStarComponent::DROITE));
                            steeringAStarComponent.m_priorityQueue.push(steeringAStarComponent.m_parcoureMap.find(get)->second);
                        }
                        get.x++;
                    }
                    if (caseAiRecherche.droite)
                    {
                        get.x++;
                        if (auto it3 = steeringAStarComponent.m_parcoureMap.find(get); it3 != steeringAStarComponent.m_parcoureMap.end())
                        {}
                        else
                        {
                            steeringAStarComponent.m_parcoureMap.emplace(get, SteeringAStarComponent::CaseCalcul(GetDistance(get,positionI), recherche.parcourue + 1.f, get, SteeringAStarComponent::GAUCHE));
                            steeringAStarComponent.m_priorityQueue.push(steeringAStarComponent.m_parcoureMap.find(get)->second);
                        }
                        get.x--;
                    }

                    if (recherche.position == positionI)
                    {
                        trouver = true;
                    }
                }

        }
    }
    else
    {
        steeringAStarComponent.isActif = false;
        return;
    }

}




void SteeringAStarSystem::onStart(Registry& registry)
{

}

void SteeringAStarSystem::onUpdate(Registry& registry, float dt)
{
    registry.view<TableauDeplacement >([&](Entity n, TableauDeplacement& tableauDeplacement)
    {
            registry.view<SteeringAStarComponent, Transform2D, SteeringSeekComponent >([&](Entity e, SteeringAStarComponent& steeringAStarComponent,Transform2D& transform2D, SteeringSeekComponent& steeringSeekComponent)
        {
            sf::Vector2i  emplacement = tableauDeplacement.getPosition(transform2D.getPosition());
            if (steeringAStarComponent.isActif)
            {
                sf::Vector2i emplace = {-1,-1};
                float distance = -1.f;
                bool drapeau =false;
                for (int x = 0; x < 3; ++x)
                {
                    for (int y = 0; y < 3; ++y)
                    {
                        if (auto it = tableauDeplacement.m_TableauDeplacementMap.find(sf::Vector2i(emplacement.x +x-1, emplacement.y +y-1)); it != tableauDeplacement.m_TableauDeplacementMap.end())
                        {
                            if (auto it2 = steeringAStarComponent.m_parcoureMap.find(sf::Vector2i(emplacement.x +x-1, emplacement.y +y-1)); it2 != steeringAStarComponent.m_parcoureMap.end())
                            {
                                SteeringAStarComponent::CaseCalcul& case_calcul = it2->second;
                                if (case_calcul.resultat < distance || distance < 0.f)
                                {
                                    emplace = case_calcul.position;
                                    distance = case_calcul.resultat;
                                }
                                drapeau =true;
                            }
                        }
                    }
                }
                if (drapeau)
                {
                    sf::Vector2f pos = transform2D.getPosition();
                    sf::Vector2i posi = tableauDeplacement.getPosition(pos);

                    if (auto it = steeringAStarComponent.m_parcoureMap.find(tableauDeplacement.getPosition(pos)); it != steeringAStarComponent.m_parcoureMap.end())
                    {
                        if (!steeringSeekComponent.isActif)
                        {
                            SteeringAStarComponent::CaseCalcul caseCalul = it->second;
                            steeringSeekComponent.isActif = true;
                            switch (caseCalul.direction) // nom de ton champ enum
                            {
                                case SteeringAStarComponent::ARRIVER:
                                // C'est la destination → fin de la reconstruction du chemin
                                steeringAStarComponent.isActif = false;
                                steeringAStarComponent.m_parcoureMap.clear();
                                break;
                            case SteeringAStarComponent::HAUT:
                                posi.y--;
                                steeringSeekComponent.isActif = true;
                                steeringSeekComponent.positionCible = tableauDeplacement.getPosition(posi);
                                break;
                            case SteeringAStarComponent::BAS:
                                posi.y++;
                                steeringSeekComponent.isActif = true;
                                steeringSeekComponent.positionCible = tableauDeplacement.getPosition(posi);
                                break;
                            case SteeringAStarComponent::GAUCHE:
                                posi.x--;
                                steeringSeekComponent.isActif = true;
                                steeringSeekComponent.positionCible = tableauDeplacement.getPosition(posi);
                                break;
                            case SteeringAStarComponent::DROITE:
                                posi.x++;
                                steeringSeekComponent.isActif = true;
                                steeringSeekComponent.positionCible = tableauDeplacement.getPosition(posi);
                                break;
                            }
                        }
                    }
                    else
                    {
                        if (auto it = steeringAStarComponent.m_parcoureMap.find(emplace); it != steeringAStarComponent.m_parcoureMap.end())
                        {
                            if (!steeringSeekComponent.isActif)
                            {
                                SteeringAStarComponent::CaseCalcul caseCalul = it->second;
                                steeringSeekComponent.isActif = true;
                                switch (caseCalul.direction) // nom de ton champ enum
                                {
                                    case SteeringAStarComponent::ARRIVER:
                                    // C'est la destination → fin de la reconstruction du chemin
                                    steeringAStarComponent.isActif = false;
                                    steeringAStarComponent.m_parcoureMap.clear();
                                    break;
                                case SteeringAStarComponent::HAUT:
                                    emplace.y--;
                                    steeringSeekComponent.isActif = true;
                                    steeringSeekComponent.positionCible = tableauDeplacement.getPosition(emplace);
                                    break;
                                case SteeringAStarComponent::BAS:
                                    emplace.y++;
                                    steeringSeekComponent.isActif = true;
                                    steeringSeekComponent.positionCible = tableauDeplacement.getPosition(emplace);
                                    break;
                                case SteeringAStarComponent::GAUCHE:
                                    emplace.x--;
                                    steeringSeekComponent.isActif = true;
                                    steeringSeekComponent.positionCible = tableauDeplacement.getPosition(emplace);
                                    break;
                                case SteeringAStarComponent::DROITE:
                                    emplace.x++;
                                    steeringSeekComponent.isActif = true;
                                    steeringSeekComponent.positionCible = tableauDeplacement.getPosition(emplace);
                                    break;
                                }
                            }
                        }
                    }
                }
                if (!drapeau)
                {
                    sf::Vector2f pos = transform2D.getPosition();
                    GenerateParcoureMap(pos, steeringAStarComponent, e, tableauDeplacement, registry);
                }
            }
        });
    });

}