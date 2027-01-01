#pragma once
#include <forge/AssetManager.h>   // ModelData
#include <forge/Transform.h>
#include <forge/TriggerVolume.h>

#include <glm/glm.hpp>

#include <memory>
#include <string>

struct BonfireVolume {
    std::unique_ptr<forge::TriggerVolume> trigger;
    int bonfireId = 0;
    int targetFlag = 0;
    glm::vec3 position = { 0.0f, 0.0f, 0.0f };

    // light properties
    glm::vec3 lightColor = { 1.0f, 0.45f, 0.05f };
    float lightIntensity = 8.0f;
    float lightRange = 12.0f;
};
struct WeaponPickup  {
    std::unique_ptr<forge::TriggerVolume> trigger;
    std::unique_ptr<forge::Transform> transform;
    forge::ModelData model;
    std::string weaponId;
    bool respawns = false;
    bool collected = false;
};
