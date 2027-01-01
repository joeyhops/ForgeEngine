#include "GameFlowSystem.h"
#include "HitFeedback.h"

#include <forge/CombatComponent.h>
#include <forge/Events.h>
#include <forge/Logger.h>

#include <algorithm>
#include <utility>

GameFlowSystem::GameFlowSystem(forge::SystemScheduler& scheduler,
                               const forge::CombatComponent& player,
                               std::function<void()> onDeath,
                               std::function<void()> onRespawn)
  : m_scheduler(scheduler), m_player(player),
    m_onDeath(std::move(onDeath)), m_onRespawn(std::move(onRespawn)),
    m_hitSubscription(forge::EventBus::subscribeScoped<forge::EntityHitEvent>(
      [this](const forge::EntityHitEvent& e) {
        const float stop = isHeavyHit(e) ? k_hitStopHeavy : k_hitStopLight;
        m_hitStopTimer = std::max(m_hitStopTimer, stop);
      }))
{
  SetGates(forge::k_gateAlways); // it has to run to be able to unfreeze
}

void GameFlowSystem::enter(State next, float duration) {
  m_state = next;
  m_duration = duration;
  m_timer = duration;
}

// Mirrors the early returns of the old onUpdate one for one
forge::FrameGate GameFlowSystem::step(float dt) {
  using forge::FrameGate;

  if (m_state != State::Playing) {
    m_timer -= dt;
    const bool done = m_timer <= 0.0f;

    switch (m_state) {
      case State::DeathSequence:
        if (done) {
          enter(State::YouDied, k_youDiedDuration);
          LOG_INFO("[Flow] YOU DIED");
        }
        return FrameGate::Sequence; // this frame still belongs to the death animation

      case State::YouDied:
        if (done) {
          m_hitStopTimer = 0.0f;
          if (m_onRespawn) m_onRespawn();
          enter(State::Respawning, k_respawnDuration);
        }
        return FrameGate::SequenceHold;

      case State::Respawning:
        if (done) enter(State::Playing, 0.0f);
        return FrameGate::Sequence;

      case State::Playing:
        break;
    }
  }

  if (m_hitStopTimer > 0.0f) {
    m_hitStopTimer -= dt;
    return FrameGate::HitStop;
  }

  if (!m_player.isAlive()) {
    enter(State::DeathSequence, k_deathDuration);
    if (m_onDeath) m_onDeath();
    LOG_INFO("[Flow] Death sequence started");
    return FrameGate::SequenceHold;
  }

  return FrameGate::Run;
}
