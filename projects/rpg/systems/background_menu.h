#pragma once
#include "game_systems.h"
#include "ecs/registry.h"
#include  "components/transform2d.h"
#include "components/geometry.h"

#include "../components/background_menu.h"

class background_menu_system : public ISystem {
public:
    background_menu_system() { priority = 3; }

    void onStart(Registry& registry) override {
        
    }

    void onUpdate(Registry& registry, float dt) override {
        registry.view<background_menu, Transform2D, Geometry>([&](auto entity, background_menu& bg, Transform2D& transform, Geometry& geom) {
            bg.time += dt;
            auto& geoData = std::get<Geometry::BoxData>(geom.data);

            if (bg.time >= bg.frameRate) {
                bg.time -= bg.frameRate;
                bg.current = (bg.current < bg.max) ? (bg.current + 1) : bg.min;
                geoData.style.textureId = bg.path + std::to_string(bg.current) + ".png";
            }

            float alpha = 1.0f;

            if (bg.transitionSpeed > 0.0f) {
                if (bg.time < bg.transitionSpeed) {
                    alpha = bg.time / bg.transitionSpeed; // Fade in
                } else if (bg.time > bg.frameRate - bg.transitionSpeed) {
                    alpha = (bg.frameRate - bg.time) / bg.transitionSpeed; // Fade out
                }
            }

            alpha = std::clamp(alpha, 0.0f, 1.0f);
            geoData.style.fillColor.a = static_cast<uint8_t>(alpha * 255.0f);
        });
    }

};

REGISTER_SYSTEM(background_menu_system)
