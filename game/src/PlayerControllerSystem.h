#pragma once
#include <forge/EntitySystem.h>

#include <glm/glm.hpp>

struct MovementTuning;
class EnemyEntity;
class InputBuffer;
class InputManager;
class PlayerEntity;

// Input -> intent: lock-on, dodge, locomotion params, desired direction.
// Must run before AnimationSystem so params and triggers apply this frame.
class PlayerControllerSystem : public forge::IEntitySystem {
public:
  struct Deps {
    const InputManager& input;    // held keys
    InputBuffer& buffer;          // one-shot presses
    EnemyEntity& enemy;           // the only lock-on candidate for now
    const MovementTuning& tuning;
  };

  PlayerControllerSystem(PlayerEntity& player, const Deps& deps)
    : m_player(player), m_deps(deps) {}

  const char* Name() const override { return "PlayerController"; }
  bool WantsStage(forge::UpdateStage stage) const override {
    return stage == forge::UpdateStage::PrePhysics;
  }
  void UpdateSystem(forge::UpdateStage stage, float dt) override;

private:
  void updateLockOn();
  void tryDodge(const glm::vec3& toTarget, const glm::vec3& strafeRight);
  void updateLocomotion(const glm::vec3& move, const glm::vec3& toTarget,
                        const glm::vec3& strafeRight, float dt);

  PlayerEntity& m_player;
  Deps m_deps;

  static constexpr float k_lockOnRange = 15.0f;      // metres
  static constexpr float k_locoParamSmoothing = 10.0f;
};
