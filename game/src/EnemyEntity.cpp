#include "EnemyEntity.h"

#include <forge/AISystem.h>
#include <forge/AnimationSystem.h>
#include <forge/CharacterSyncSystem.h>
#include <forge/CombatSystem.h>
#include <forge/DebugUI.h>
#include <forge/EventBus.h>
#include <forge/Events.h>
#include <forge/Logger.h>
#include <forge/LuaState.h>
#include <forge/PhysicsWorld.h>

#include <algorithm>
#include <sstream>

void EnemyEntity::setup(forge::PhysicsWorld& physics,
                         forge::LuaState& lua,
                         forge::DebugUI& debugUI)
{
  using namespace forge;

  skinnedModel = AssetManager::loadSkinnedModel("models/characters/anim/ybot_idle.glb");

  transform = std::make_unique<Transform>();
  transform->setPosition({ 0.0f, 0.0f, -4.0f });
  transform->setScale({ 0.01f, 0.01f, 0.01f });
  transform->setEulerAngles({ 90.0f, 0.0f, 0.0f });

  controller = std::make_unique<CharacterController>(physics, *transform, 0.3f, 0.9f);
  

  animator = std::make_unique<forge::Animator>();
  animator->setOwnerName("enemy");
  animator->setSkeleton(skinnedModel.skeleton);

  auto graphDef = GraphDefinition::LoadFromJson("assets/anim/enemy_graph.json");
  if (!graphDef) {
    LOG_ERROR("[EnemyEntity] Failed toload enemy_graph.json");
    return;
  }
  animator->setGraph(GraphInstance::Create(graphDef));

  this->combat = std::make_unique<CombatComponent>("enemy", 400.0f, 100.0f, 60.0f);
  this->combat->setAnimator(animator.get());
  this->combat->setParamTable(&animator->getParams());

  this->combat->onDeath = [&lua, this]() {
    animator->getParams().setBool("isDead", true);
    lua.callFunction("onEnemyDeath");
  };
  this->combat->onHit = [&lua](const HitEvent& h) {
    lua.callFunction("onEnemyHit", h.damage, h.damageType);
  };

  ai = std::make_unique<forge::AIComponent>("enemy", *transform, *this->combat);

  ai->onPlayerDetected = [&lua]() { lua.callFunction("onPlayerDetected"); };
  ai->onPlayerLost = [&lua]() { lua.callFunction("onPlayerLost"); };
  ai->onChooseAttack = [&lua]() -> std::string {
    sol::protected_function fn = lua.get()["onChooseAttack"];
    if (!fn.valid()) return "r1";

    sol::protected_function_result res = fn();
    if (!res.valid()) {
      sol::error err = res;
      LOG_ERROR("[Enemy] onChooseAttack error: {}", err.what());
      return "r1";
    }
    if (res.get_type() != sol::type::string) {
      LOG_ERROR("[Enemy] onChooseAttack must return an attack name");
      return "r1";
    }
    return res.get<std::string>();
  };

  equipment = std::make_unique<EquipmentComponent>("enemy");
  equipment->setAnimator(animator.get());

  equipment->onEquip = [this, &lua](EquipmentComponent::Slot slot, const WeaponDef* def) {
    if (slot == EquipmentComponent::RIGHT_HAND) {
      this->combat->setWeapon(def);
      weaponModel = AssetManager::loadWeaponModel(*def);
      lua.callFunction("onEnemyEquip", static_cast<int>(slot), def->id);
    }
  };
  equipment->onUnequip = [this, &lua](EquipmentComponent::Slot slot) {
    if (slot == EquipmentComponent::RIGHT_HAND) {
      this->combat->setWeapon(nullptr);
      weaponModel = ModelData{};
      lua.callFunction("onEnemyUnequip", static_cast<int>(slot));
    }
  };

  this->combat->setGhostObject(controller->getGhostObject());

  auto& L = lua.get();
  L["enemyCombat"] = this->combat.get();
  L["enemyTransform"] = transform.get();
  L["enemyAnim"] = &animator->getParams();
  L["enemyAI"] = ai.get();
  L["enemyEquipment"] = equipment.get();

  debugUI.registerAnimator(animator.get(), "Enemy");
  debugUI.registerAIComponent(ai.get());
//  debugUI.registerEquipmentComponent(equipment.get());

  LOG_INFO("[Enemy] ready - skeleton: {} bones", skinnedModel.skeleton.size());
}

void EnemyEntity::wireSystems(const forge::Transform& target, forge::LuaState& lua) {
  using namespace forge;

  auto& brain = AddSystem<AISystem>(*ai, *transform, *controller, *animator, target);
  brain.onUpdated = [&lua](float dt) { lua.callFunction("onAIUpdate", dt); };

  AddSystem<AnimationSystem>(*animator);

  AddSystem<CharacterSyncSystem>(CharacterSyncSystem::Refs{
    *controller, *transform, *animator, *equipment, *combat, skinnedModel
  });
}

void EnemyEntity::setActive(bool on, forge::CombatSystem& combatSystem) {
  active = on;
  if (on) combatSystem.registerCombatant(combat.get());
  else combatSystem.unregisterCombatant(combat.get());
}

void EnemyEntity::teardown() {}

void EnemyEntity::reset(forge::LuaState& lua) {
  if (!combat || !controller || !ai) return;
  combat->revive();
  controller->warpAndSettle(spawnPos);
  ai->reset();
  lua.callFunction("onEnemyReset"); // script-side state such as the enrage flag
}
