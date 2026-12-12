#include "ecs/behavior_factory.h"

BehaviorFactory& BehaviorFactory::get() {
        static BehaviorFactory instance;
        return instance;
    }

void BehaviorFactory::removeModule() {
    for (const auto& [name, type] : m_module) {
        m_creators.erase(name);
        m_files.erase(name);
        m_names.erase(type);
    }
    m_module.clear();
}
