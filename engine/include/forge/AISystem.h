#pragma once
#include <forge/EntitySystem.h>

#include <functional>

namespace forge {

class AIComponent;
class Animator;
class CharacterController;
class Transform;

// Ticks an AIComponent and turns the movement it asks for into a walk direction.
// Must run before AnimationSystem on the same entity so mvoeSpeed and attack
// triggers set here reach the graph this frame
class AISystem : public IEntitySystem {
public:
  AISystem(AIComponent& ai, Transform& self, CharacterController& controller,
           Animator& animator, const Transform& target)
    : m_ai(ai), m_self(self), m_controller(controller),
      m_animator(animator), m_target(target) {}

  // Runs right after the AI has ticked, before its movement is read.
  // The game uses it to call Lua's onAIUpdate.
  std::function<void(float dt)> onUpdated;

  const char* Name() const override { return "AI"; }
  bool WantsStage(UpdateStage stage) const override { return stage == UpdateStage::PrePhysics; }
  void UpdateSystem(UpdateStage stage, float dt) override;
private:
  AIComponent& m_ai;
  Transform& m_self;
  CharacterController& m_controller;
  Animator& m_animator;
  const Transform& m_target;
};

}
