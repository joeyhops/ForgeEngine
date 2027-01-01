#pragma once
#include <forge/AIComponent.h>
#include <forge/Animator.h>
#include <forge/AssetManager.h>
#include <forge/CharacterController.h>
#include <forge/CombatComponent.h>
#include <forge/EntitySystem.h>
#include <forge/EquipmentComponent.h>
#include <forge/Transform.h>

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <unordered_map>

namespace forge {
  class PhysicsWorld;
  class LuaState;
  class CombatSystem;
  class DebugUI;
}

class EnemyEntity : public forge::Entity {
public:
  EnemyEntity() = default;

  bool IsActive() const override{ return active; }

  void setup(forge::PhysicsWorld& physics,
             forge::LuaState& lua,
             forge::DebugUI& debugUI);
  void teardown();

  // Adds this entities systems. Call once after setup()
  void wireSystems(const forge::Transform& target, forge::LuaState& lua);

  // the only way to set active
  void setActive(bool on, forge::CombatSystem& combatSystem);

  void reset(forge::LuaState& lua);

  forge::SkinnedModelData skinnedModel;
  std::unique_ptr<forge::Transform> transform;
  std::unique_ptr<forge::CharacterController> controller;
  std::unique_ptr<forge::CombatComponent> combat;
  std::unique_ptr<forge::EquipmentComponent> equipment;
  std::unique_ptr<forge::AIComponent> ai;
  std::unique_ptr<forge::Animator> animator;
  forge::ModelData weaponModel;

  bool active = false;
  bool respawns = true;
  int deathFlag = -1;

  glm::vec3 spawnPos = { 0.0f, 0.0f, -4.0f };

};
