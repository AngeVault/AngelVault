#include "ecs/component_registry.h"

ComponentRegistry& ComponentRegistry::get() {
        static ComponentRegistry instance;
        return instance;
    }