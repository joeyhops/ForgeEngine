#pragma once
#include <forge/EntitySystem.h>

#include <glm/glm.hpp>

#include <string>

class PlayerEntity;

// Intent or root motion -> walk direction and facing.
// Must run after AnimationSystem, which produces root motion and events, and
// before the Physics stage, which consumes the walk direction.
class PlayerMotorSystem : public forge::IEntitySystem {
public:
  explicit PlayerMotorSystem(PlayerEntity& player) : m_player(player) {}

  const char* Name() const override { return "PlayerMotor"; }
  bool WantsStage(forge::UpdateStage stage) const override {
    return stage == forge::UpdateStage::PrePhysics;
  }
  void UpdateSystem(forge::UpdateStage stage, float dt) override;

private:
  void readAnimEvents(const std::string& state);
  void beginRootMotion(const std::string& payload);
  void endRootMotion();

  glm::vec3 computeRootDelta() const; // world space, metres this frame
  void turn(float dt);

  PlayerEntity& m_player;

  static constexpr float k_turnRateDeg = 540.0f;    // deg/s, free movement
  static constexpr float k_lockOnTurnRate = 1080.0f; // deg/s, locked on
};
