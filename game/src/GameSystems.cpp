#include "GameSystems.h"
#include "EnemyEntity.h"
#include "HitFeedback.h"
#include "InputBuffer.h"
#include "InputManager.h"
#include "PlayerEntity.h"

#include <forge/AssetManager.h>
#include <forge/DebugUI.h>
#include <forge/Events.h>
#include <forge/FlagManager.h>
#include <forge/Logger.h>
#include <forge/LuaState.h>
#include <forge/SystemScheduler.h>
#include <forge/ThirdPersonCamera.h>

#include <GLFW/glfw3.h>

#include <algorithm>
#include <cstdlib>

using forge::EntityHitEvent;
using forge::EventBus;

// ---- HitFlashSystem --------------------------------------------------------

HitFlashSystem::HitFlashSystem()
  : m_hitSubscription(EventBus::subscribeScoped<EntityHitEvent>(
      [this](const EntityHitEvent& e) { if (e.defenderName == "player") m_alpha = 1.0f; }))
{
  SetGates(forge::k_gateAlways);
}

void HitFlashSystem::UpdateSystem(forge::UpdateStage, float dt) {
  m_alpha = std::max(0.0f, m_alpha - k_decayRate * dt);
}

// ---- CameraShakeSystem -----------------------------------------------------

CameraShakeSystem::CameraShakeSystem(forge::ThirdPersonCamera& camera)
  : m_camera(camera),
    m_hitSubscription(EventBus::subscribeScoped<EntityHitEvent>(
      [this](const EntityHitEvent& e) { if (isHeavyHit(e)) m_timer = k_duration; }))
{
  SetGates(forge::k_gateAlways); // the timer has always run through hit-stop
}

void CameraShakeSystem::UpdateSystem(forge::UpdateStage, float dt) {
  if (m_timer <= 0.0f) {
    m_camera.setTraumaOffset({ 0.0f, 0.0f, 0.0f });
    return;
  }
  m_timer -= dt;
  const float t = m_timer / k_duration;
  const float magnitude = k_magnitude * t * t;

  auto jitter = [&] { return ((rand() % 1000) / 1000.0f - 0.5f) * 2.0f * magnitude; };
  const float x = jitter();
  const float y = jitter();
  m_camera.setTraumaOffset({ x, y, 0.0f });
}

// ---- DamageNumberSystem ----------------------------------------------------

DamageNumberSystem::DamageNumberSystem()
  : m_hitSubscription(EventBus::subscribeScoped<EntityHitEvent>(
      [this](const EntityHitEvent& e) {
        m_numbers.push_back({ e.hitPosition + glm::vec3(0.0f, 1.2f, 0.0f),
                              e.damage, k_lifetime, isHeavyHit(e) });
      }))
{}

void DamageNumberSystem::UpdateSystem(forge::UpdateStage, float dt) {
  for (auto& n : m_numbers) {
    n.worldPos.y += k_riseSpeed * dt;
    n.lifetime -= dt;
  }
  m_numbers.erase(
    std::remove_if(m_numbers.begin(), m_numbers.end(),
                   [](const Number& n) { return n.lifetime <= 0.0f; }),
    m_numbers.end());
}

// ---- InputSystem -----------------------------------------------------------

void InputSystem::UpdateSystem(forge::UpdateStage, float dt) {
  using forge::FrameGate;
  InputManager& input = m_deps.input;
  InputBuffer& buffer = m_deps.buffer;

  input.update(m_deps.window, m_deps.camera.getHorizontalForward(), m_deps.player.forward);

  // Presses made while dead or respawning are dropped, not replayed on the first live frame
  const FrameGate gate = m_deps.scheduler.Gate();
  if (gate != FrameGate::Run && gate != FrameGate::HitStop) {
    buffer.clear();
    return;
  }

  if (gate == FrameGate::Run) buffer.tick(dt); // time stands still during hit-stop
  for (InputAction a : { InputAction::AttackLight, InputAction::AttackHeavy, InputAction::Dodge,
                         InputAction::LockOn, InputAction::Interact, InputAction::BonfireInteract,
                         InputAction::ReloadScript, InputAction::ToggleUIMouse })
    if (input.isPressed(a)) buffer.record(a);
}

// ---- LookSystem ------------------------------------------------------------

LookSystem::LookSystem(const Deps& deps) : m_deps(deps) {
  SetGates(static_cast<forge::GateMask>(
    forge::k_gateRunOnly | forge::GateBit(forge::FrameGate::HitStop)));
}

void LookSystem::UpdateSystem(forge::UpdateStage, float) {
  if (m_deps.buffer.consume(InputAction::ToggleUIMouse)) {
    m_uiMouseMode = !m_uiMouseMode;
    glfwSetInputMode(m_deps.window, GLFW_CURSOR,
                     m_uiMouseMode ? GLFW_CURSOR_NORMAL : GLFW_CURSOR_DISABLED);
    m_deps.input.resetLookTracking();
    LOG_INFO("[Game] UI Mouse Mode: {}", m_uiMouseMode ? "ON" : "OFF");
  }

  if (m_uiMouseMode || m_deps.debugUI.isCapturingMouse()) return;
  const glm::vec2& look = m_deps.input.getLookDelta();
  if (look.x != 0.0f || look.y != 0.0f)
    m_deps.camera.applyMouseDelta(look.x, look.y); // does nothing while locked on
}

// ---- TriggerSystem ---------------------------------------------------------

void TriggerSystem::UpdateSystem(forge::UpdateStage, float) {
  for (auto& volume : m_level.volumes) volume->update();
  for (auto& bonfire : m_level.bonfires) bonfire.trigger->update();
  for (auto& inst : m_level.mapEntities)
    if (inst.trigger) inst.trigger->update();
  for (auto& pickup : m_level.pickups)
    if (!pickup.collected) pickup.trigger->update();
}

// ---- Lua hooks -------------------------------------------------------------

void CombatScriptSystem::UpdateSystem(forge::UpdateStage, float dt) {
  auto table = m_lua.get().create_table();
  table["attackLight"] = m_buffer.peek(InputAction::AttackLight);
  table["attackHeavy"] = m_buffer.peek(InputAction::AttackHeavy);
  table["guard"] = m_input.isHeld(InputAction::Guard);
  m_lua.callFunction("onCombatUpdate", dt, table);

  // The script sets a flag back to false once it has used the press
  if (!table["attackLight"].get_or(false)) m_buffer.consume(InputAction::AttackLight);
  if (!table["attackHeavy"].get_or(false)) m_buffer.consume(InputAction::AttackHeavy);
}

void QuestScriptSystem::UpdateSystem(forge::UpdateStage, float dt) {
  m_lua.callFunction("onQuestUpdate", dt);
}

// ---- InteractionSystem -----------------------------------------------------

void InteractionSystem::UpdateSystem(forge::UpdateStage, float) {
  if (m_deps.buffer.consume(InputAction::BonfireInteract)) tryRest();
  if (m_deps.buffer.consume(InputAction::Interact)) tryPickup();
  if (m_deps.buffer.consume(InputAction::ReloadScript))
    m_deps.lua.loadScript(forge::AssetManager::getAssetRoot() + "scripts/combat/player_combat.lua");
}

void InteractionSystem::tryRest() {
  for (auto& bonfire : m_deps.bonfires) {
    if (!bonfire.trigger->isOverlapping()) continue;

    m_deps.player.combat->healToFull();
    if (bonfire.targetFlag != 0) m_deps.flags.set(bonfire.targetFlag, true);
    m_deps.flags.saveToFile(m_deps.savePath);
    EventBus::publish(forge::RestEvent{ bonfire.bonfireId });
    m_deps.lua.callFunction("onBonfireRest", bonfire.bonfireId);
    LOG_INFO("[Level] Bonfire {} rest - player healed, flags saved", bonfire.bonfireId);
    return;
  }
}

void InteractionSystem::tryPickup() {
  for (auto& pickup : m_deps.pickups) {
    if (pickup.collected || !pickup.trigger->isOverlapping()) continue;

    m_deps.player.equipment->equip(forge::EquipmentComponent::RIGHT_HAND, pickup.weaponId);
    if (!pickup.respawns) {
      pickup.collected = true;
      pickup.trigger->setEnabled(false);
    }
    LOG_INFO("[Level] Player picked up '{}'", pickup.weaponId);
    return;
  }
}

// ---- HitboxTrailSystem -----------------------------------------------------

void HitboxTrailSystem::Tracked::Update(const forge::CombatComponent& combat, bool active) {
  const Phase phase = active ? combat.getAttackPhase() : Phase::None;
  // Any None -> attacking edge starts a new swing. The old check wanted
  // Startup exactly and missed an attack whose first frame was already Active.
  if (previous == Phase::None && phase != Phase::None) trail.clear();
  if (phase == Phase::Active) trail.push(combat.getWorldCapsules());
  previous = phase;
}

void HitboxTrailSystem::UpdateSystem(forge::UpdateStage, float) {
  m_playerTrail.Update(*m_player.combat, true);
  m_enemyTrail.Update(*m_enemy.combat, m_enemy.IsActive());
}
