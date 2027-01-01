#include <forge/AISystem.h>
#include <forge/AIComponent.h>
#include <forge/Animator.h>
#include <forge/CharacterController.h>
#include <forge/Transform.h>

#include <glm/glm.hpp>

namespace forge {

void AISystem::UpdateSystem(UpdateStage, float dt) {
  // AIComponent moves its Transform directly. Let it, read how far it went, then
  // put it back and hand the displacement to the capsule so walls still apply.
  const glm::vec3 before = m_self.getPosition();
  m_ai.update(dt, m_target.getPosition());
  if (onUpdated) onUpdated(dt);

  glm::vec3 displacement = m_self.getPosition() - before;
  displacement.y = 0.0f;
  m_self.setPosition(before);
  m_controller.setWalkDirection(displacement);

  const bool moving = glm::length(displacement) > 0.0001f;
  m_animator.getParams().setFloat("moveSpeed", moving ? 1.0f : 0.0f);
}

}
