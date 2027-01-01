#pragma once
#include <forge/EntitySystem.h>
#include <forge/EventBus.h>
#include <forge/SystemScheduler.h>

#include <functional>

namespace forge { class CombatComponent; }

// Death -> YOU DIED -> respawn -> play, plus hit-stop. Decides the frame gate.
class GameFlowSystem : public forge::IEntitySystem {
public:
  enum class State { Playing, DeathSequence, YouDied, Respawning };

  GameFlowSystem(forge::SystemScheduler& scheduler,
                 const forge::CombatComponent& player,
                 std::function<void()> onDeath,
                 std::function<void()> onRespawn);

  const char* Name() const override { return "GameFlow"; }
  bool WantsStage(forge::UpdateStage stage) const override {
    return stage == forge::UpdateStage::FrameStart;
  }
  void UpdateSystem(forge::UpdateStage, float dt) override { m_scheduler.SetGate(step(dt)); }

  // For the death overlay
  State GetState() const { return m_state; }
  float Timer() const { return m_timer; }
  float Duration() const { return m_duration; }

private:
  forge::FrameGate step(float dt);
  void enter(State next, float duration);

  forge::SystemScheduler& m_scheduler;
  const forge::CombatComponent& m_player;
  std::function<void()> m_onDeath;
  std::function<void()> m_onRespawn;

  State m_state = State::Playing;
  float m_timer = 0.0f;
  float m_duration = 0.0f;
  float m_hitStopTimer = 0.0f;

  forge::ScopedSubscription m_hitSubscription;

  static constexpr float k_deathDuration   = 2.0f;
  static constexpr float k_youDiedDuration = 2.5f;
  static constexpr float k_respawnDuration = 1.0f;
  static constexpr float k_hitStopLight = 0.050f;
  static constexpr float k_hitStopHeavy = 0.100f;
};
