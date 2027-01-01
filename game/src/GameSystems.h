#pragma once
#include "LevelTypes.h"

#include <forge/CombatComponent.h>
#include <forge/EntitySystem.h>
#include <forge/EventBus.h>
#include <forge/HitboxTypes.h>
#include <forge/map/EntityAssembler.h>

#include <glm/glm.hpp>

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct GLFWwindow;
class EnemyEntity;
class InputBuffer;
class InputManager;
class PlayerEntity;

namespace forge {
  class DebugUI;
  class FlagManager;
  class LuaState;
  class SystemScheduler;
  class ThirdPersonCamera;
}

// ---- FrameStart ------------------------------------------------------------

// Applies a level change requested through Lua's loadLevel. First thing in the
// frame, so no trigger, hit or script callback is on the stack when the old
// level is torn down.
class LevelLoadSystem : public forge::IEntitySystem {
public:
  explicit LevelLoadSystem(std::function<void()> apply) : m_apply(std::move(apply)) {
    SetGates(forge::k_gateAlways);
  }

  const char* Name() const override { return "LevelLoad"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float) override { m_apply(); }

private:
  std::function<void()> m_apply;
};

// Red tint when the player is hurt. renderHUD() draws it.
class HitFlashSystem : public forge::IEntitySystem {
public:
  HitFlashSystem();

  const char* Name() const override { return "HitFlash"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

  float Alpha() const { return m_alpha; }

private:
  float m_alpha = 0.0f;
  forge::ScopedSubscription m_hitSubscription;

  static constexpr float k_decayRate = 2.2f; // per second
};

class CameraShakeSystem : public forge::IEntitySystem {
public:
  explicit CameraShakeSystem(forge::ThirdPersonCamera& camera);

  const char* Name() const override { return "CameraShake"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  forge::ThirdPersonCamera& m_camera;
  float m_timer = 0.0f;
  forge::ScopedSubscription m_hitSubscription;

  static constexpr float k_duration = 0.28f;  // seconds
  static constexpr float k_magnitude = 0.10f; // metres
};

class DamageNumberSystem : public forge::IEntitySystem {
public:
  struct Number {
    glm::vec3 worldPos;
    float damage;
    float lifetime; // seconds remaining
    bool heavy;
  };
  static constexpr float k_lifetime = 1.0f;  // seconds visible
  static constexpr float k_riseSpeed = 1.2f; // m/s upward drift

  DamageNumberSystem();

  const char* Name() const override { return "DamageNumbers"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

  const std::vector<Number>& Numbers() const { return m_numbers; }

private:
  std::vector<Number> m_numbers;
  forge::ScopedSubscription m_hitSubscription;
};

// The one place input is polled, and the one place the buffer is filled.
// Runs in every gate, so the key state never goes stale.
class InputSystem : public forge::IEntitySystem {
public:
  struct Deps {
    InputManager& input;
    InputBuffer& buffer;
    GLFWwindow* window;
    const forge::ThirdPersonCamera& camera;
    const PlayerEntity& player;
    const forge::SystemScheduler& scheduler; // to know which gate we are in
  };
  explicit InputSystem(const Deps& deps) : m_deps(deps) { SetGates(forge::k_gateAlways); }

  const char* Name() const override { return "Input"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  Deps m_deps;
};

// Mouse look and the cursor toggle. Also runs during hit-stop.
class LookSystem : public forge::IEntitySystem {
public:
  struct Deps {
    InputManager& input;
    InputBuffer& buffer;
    forge::ThirdPersonCamera& camera;
    forge::DebugUI& debugUI;
    GLFWwindow* window;
  };
  explicit LookSystem(const Deps& deps);

  const char* Name() const override { return "Look"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::FrameStart; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  Deps m_deps;
  bool m_uiMouseMode = false;
};

// ---- PostPhysics -----------------------------------------------------------

// References to containers ForgeGame owns and setupLevel() refills
struct LevelTriggers {
  std::vector<std::unique_ptr<forge::TriggerVolume>>& volumes;
  std::vector<BonfireVolume>& bonfires;
  std::vector<forge::EntityInstance>& mapEntities;
  std::vector<WeaponPickup>& pickups;
};

class TriggerSystem : public forge::IEntitySystem {
public:
  explicit TriggerSystem(const LevelTriggers& level) : m_level(level) {}

  const char* Name() const override { return "Triggers"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::PostPhysics; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  LevelTriggers m_level;
};

class CombatScriptSystem : public forge::IEntitySystem {
public:
  CombatScriptSystem(forge::LuaState& lua, const InputManager& input, InputBuffer& buffer)
    : m_lua(lua), m_input(input), m_buffer(buffer) {}

  const char* Name() const override { return "CombatScript"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::PostPhysics; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  forge::LuaState& m_lua;
  const InputManager& m_input;
  InputBuffer& m_buffer;
};

class QuestScriptSystem : public forge::IEntitySystem {
public:
  explicit QuestScriptSystem(forge::LuaState& lua) : m_lua(lua) {}

  const char* Name() const override { return "QuestScript"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::PostPhysics; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  forge::LuaState& m_lua;
};

class InteractionSystem : public forge::IEntitySystem {
public:
  struct Deps {
    InputBuffer& buffer;
    PlayerEntity& player;
    std::vector<BonfireVolume>& bonfires;
    std::vector<WeaponPickup>& pickups;
    forge::FlagManager& flags;
    forge::LuaState& lua;
    std::string savePath;
  };
  explicit InteractionSystem(Deps deps) : m_deps(std::move(deps)) {}

  const char* Name() const override { return "Interaction"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::PostPhysics; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

private:
  void tryRest();
  void tryPickup();
  Deps m_deps;
};

struct HitboxTrail {
  static constexpr int N = 10; // frames remembered
  std::array<std::vector<forge::WorldCapsule>, N> entries;
  int head = 0;
  int count = 0;

  void push(const std::vector<forge::WorldCapsule>& caps) {
    entries[head] = caps;
    head = (head + 1) % N;
    if (count < N) count++;
  }

  void clear() {
    head = 0;
    count = 0;
    for (auto& e : entries) e.clear();
  }
};

// Debug only: remembers recent hitboxes for renderDebugOverlays()
class HitboxTrailSystem : public forge::IEntitySystem {
public:
  HitboxTrailSystem(const PlayerEntity& player, const EnemyEntity& enemy)
    : m_player(player), m_enemy(enemy) {}

  const char* Name() const override { return "HitboxTrails"; }
  bool WantsStage(forge::UpdateStage s) const override { return s == forge::UpdateStage::PostPhysics; }
  void UpdateSystem(forge::UpdateStage, float dt) override;

  const HitboxTrail& PlayerTrail() const { return m_playerTrail.trail; }
  const HitboxTrail& EnemyTrail() const { return m_enemyTrail.trail; }

private:
  using Phase = forge::CombatComponent::AttackPhase;
  struct Tracked {
    HitboxTrail trail;
    Phase previous = Phase::None;
    void Update(const forge::CombatComponent& combat, bool active);
  };

  const PlayerEntity& m_player;
  const EnemyEntity& m_enemy;
  Tracked m_playerTrail;
  Tracked m_enemyTrail;
};
