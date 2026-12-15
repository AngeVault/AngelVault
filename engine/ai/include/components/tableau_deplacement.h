//
// Created by p.pagliazzo on 07/12/2026.
//

#pragma once
#include <SFML/System/Vector2.hpp>
#include <tilemap/tilemap.h>
#include <unordered_map>
#include <cmath>



struct CaseAi
{
    enum BlocusType
    {
        Vide = 0,
        SousSol = 1,
        Sol = 2,
        SousSol_Sol = 3,
        Air = 4,
        SousSol_Air = 5,
        Sol_Air = 6,
        SousSol_Sol_Air = 7
    };
    bool gauche = true;
    bool droite = true;
    bool haut = true;
    bool bas = true;
    BlocusType blocusType = Vide;
};

struct Vector2iHash {
    std::size_t operator()(const sf::Vector2i& v) const {
        auto h1 = std::hash<int>()(v.x);
        auto h2 = std::hash<int>()(v.y);
        return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2));
    }
};

struct TableauDeplacement
{
    std::unordered_map<sf::Vector2i, CaseAi, Vector2iHash> m_TableauDeplacementMap;
    sf::Vector2f m_Taille ={0.f,0.f};
    sf::Vector2f m_TailleTile={128.f,64.f};
    void initTableauDeplacement();
    void initTableauDeplacement(TileMapData& tileMap);
    void setGauche(sf::Vector2i v, bool b);
    void setDroite(sf::Vector2i v, bool b);
    void setHaut(sf::Vector2i v, bool b);
    void setBas(sf::Vector2i v, bool b);
    void setBlocus(sf::Vector2i v, bool b);
    sf::Vector2i getPosition(sf::Vector2f);
    sf::Vector2f getPosition(sf::Vector2i);
};




inline void TableauDeplacement::initTableauDeplacement()
{
    m_TableauDeplacementMap.clear();
    for (int x = 0; x < static_cast<int>(m_Taille.x); ++x)
    {
        for (int y = 0; y < static_cast<int>(m_Taille.y); ++y)
        {
            m_TableauDeplacementMap[sf::Vector2i(x, y)];
            if (x == 0 || y == 0 || x == m_Taille.x - 1 || y == m_Taille.y - 1)
            {
                if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(x, y)); it != m_TableauDeplacementMap.end()) {
                    CaseAi* caseAi = &it->second;
                    if (x == 0)
                    {
                        caseAi->gauche = false;
                    }
                    if (y == 0)
                    {
                        caseAi->haut = false;
                    }
                    if (x == static_cast<int>(m_Taille.x) - 1)
                    {
                        caseAi->droite = false;
                    }
                    if (y == static_cast<int>(m_Taille.y) - 1)
                    {
                        caseAi->bas = false;
                    }

                }
            }
        }
    }
}

inline void TableauDeplacement::initTableauDeplacement(TileMapData& tileMap)
{
    m_TableauDeplacementMap.clear();
    for (int x = 0; x < static_cast<int>(m_Taille.x); ++x)
    {
        for (int y = 0; y < static_cast<int>(m_Taille.y); ++y)
        {
            m_TableauDeplacementMap[sf::Vector2i(x, y)];
            if (x == 0 || y == 0 || x == m_Taille.x - 1 || y == m_Taille.y - 1)
            {
                if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(x, y)); it != m_TableauDeplacementMap.end()) {
                    CaseAi* caseAi = &it->second;
                    if (x == 0)
                    {
                        caseAi->gauche = false;
                    }
                    if (y == 0)
                    {
                        caseAi->haut = false;
                    }
                    if (x == static_cast<int>(m_Taille.x) - 1)
                    {
                        caseAi->droite = false;
                    }
                    if (y == static_cast<int>(m_Taille.y) - 1)
                    {
                        caseAi->bas = false;
                    }

                    bool solide = false;

                    for (int l = 0; l < tileMap.layerCount(); ++l)
                    {
                        TileCell cell = tileMap.get(l, x, y);
                        const Tileset* ts = tileMap.tilesetOf(cell);
                        if (ts && ts->solid) { solide = true; break; }
                    }
                    if (solide)
                    {
                        setBlocus(sf::Vector2i(x, y), false);
                    }
                }
            }
        }
    }
}

inline void TableauDeplacement::setGauche(sf::Vector2i v, bool b)
{
    if (v.x > 0)
    {
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->gauche = b;
        }
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x - 1, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->droite = b;
        }
    }
}

inline void TableauDeplacement::setDroite(sf::Vector2i v, bool b)
{
    if (v.x < m_Taille.x - 1)
    {
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->droite = b;
        }
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x + 1, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->gauche = b;
        }
    }
}

inline void TableauDeplacement::setHaut(sf::Vector2i v, bool b)
{
    if (v.y > 0)
    {
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->haut = b;
        }
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y -1)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->bas = b;
        }
    }
}

inline void TableauDeplacement::setBas(sf::Vector2i v, bool b)
{
    if (v.y < m_Taille.y - 1)
    {
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->bas = b;
        }
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y + 1)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            caseAi->haut = b;
        }
    }
}

inline void TableauDeplacement::setBlocus(sf::Vector2i v, bool b)
{
    if (v.x != 0 && v.y != 0 && v.x != m_Taille.x - 1 && v.y != m_Taille.y - 1)
    {
        if (auto it = m_TableauDeplacementMap.find(sf::Vector2i(v.x, v.y)); it != m_TableauDeplacementMap.end())
        {
            CaseAi* caseAi = &it->second;
            if (!b)caseAi->blocusType = CaseAi::SousSol_Sol_Air;
            else caseAi->blocusType = CaseAi::Vide;
            setBas(v, b);
            setGauche(v, b);
            setDroite(v, b);
            setHaut(v, b);
        }
    }
}

inline sf::Vector2i TableauDeplacement::getPosition(sf::Vector2f v)
{
    float gx = v.x / m_TailleTile.x + v.y /  m_TailleTile.y;
    float gy = v.y /  m_TailleTile.y  - v.x /  m_TailleTile.x;
    return sf::Vector2i(
        static_cast<int>(std::floor(gx)),
        static_cast<int>(std::floor(gy)));
}

inline sf::Vector2f TableauDeplacement::getPosition(sf::Vector2i v)
{
    float x = (m_TailleTile.x/2) * (v.x - v.y);
    float y = (m_TailleTile.y/2) * (v.x + v.y);
    return sf::Vector2f(x, y);
}



