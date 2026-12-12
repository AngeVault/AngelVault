#pragma once
// composants dont le code n'est pas chargé (module pas compilé, fichier supprimé) : gardés tels quels
// scene_io les réécrit à l'enregistrement, sinon ils disparaîtraient au premier ctrl+s
#include "scene/component_serializer.h"

struct MissingComponents {
    Json components = Json::object();   // nom -> json lu dans le fichier
};
