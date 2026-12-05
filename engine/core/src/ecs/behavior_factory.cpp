#include "ecs/behavior_factory.h"

BehaviorFactory& BehaviorFactory::get() {
        static BehaviorFactory instance;
        return instance;
    }