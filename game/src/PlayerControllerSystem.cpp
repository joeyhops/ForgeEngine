#include "PlayerControllerSystem.h"
#include "EnemyEntity.h"
#include "InputBuffer.h"
#include "PlayerEntity.h"

#include <forge/Logger.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include <cmath>

void PlayerControllerSystem::UpdateSystem(forge::UpdateStage, float dt) {
  updateLockOn();

  auto& motion = m_player.motion;

  // Committed to a dodge: no steering until it ends
  if (m_player.animator->getCurrentStateName() == "Dodging") {
    m_player.animator->getParams().setFloat("moveSpeed", 0.0f);
    motion.moveDir = glm::vec3(0.0f);
    motion.moveSpeed = 0.0f;
    return;
  }

  const InputManager& input = m_deps.input;
  glm::vec3 move = input.getWorldMoveDir();
  glm::vec3 toTarget(0.0f);
  glm::vec3 strafeRight(1.0f, 0.0f, 0.0f);

  // Locked on: WASD is relative to the target instead of the camera
  if (m_player.lockOn.IsLocked()) {
    toTarget = m_player.lockOn.point - m_player.transform->getPosition();
    toTarget.y = 0.0f;
    if (glm::length(toTarget) > 0.001f) {
      toTarget = glm::normalize(toTarget);
      strafeRight = glm::normalize(glm::cross(toTarget, glm::vec3(0.0f, 1.0f, 0.0f)));
    }

    move = glm::vec3(0.0f);
    if (input.isHeld(InputAction::MoveForward)) move += toTarget;
    if (input.isHeld(InputAction::MoveBack))    move -= toTarget;
    if (input.isHeld(InputAction::MoveRight))   move += strafeRight;
    if (input.isHeld(InputAction::MoveLeft))    move -= strafeRight;
  }

  // Swinging, staggered or guard broken: no steering, no turning, no dodge. A dodge
  // pressed in the last moments stays in the buffer until the player is free again
  const std::string anim = m_player.animator->getCurrentStateName();
  const bool committed = m_player.inputLocked || m_player.combat->isAttacking()
    || m_player.combat->isVulnerable() || anim == "GuardHit";

  const bool rooted = committed || anim.starts_with("Guard");
  if (rooted) move = glm::vec3(0.0f);

  if (!committed && m_deps.buffer.consume(InputAction::Dodge))
    tryDodge(toTarget, strafeRight);

  updateLocomotion(move, toTarget, strafeRight, dt);

  // Facing: the target while locked on, otherwise wherever we are heading.
  // Zero (standing still, or committed) means keep the current facing.
  glm::vec3 face = (m_player.lockOn.IsLocked() && !committed) ? toTarget : move;
  face.y = 0.0f;
  if (glm::length(face) > 0.001f) motion.facingTarget = glm::normalize(face);
}

void PlayerControllerSystem::updateLockOn() {
  if (!m_deps.buffer.consume(InputAction::LockOn)) return;

  auto& lockOn = m_player.lockOn;
  if (lockOn.IsLocked()) {
    lockOn.Release();
    LOG_INFO("[Player] Lock-on released");
    return;
  }

  EnemyEntity& enemy = m_deps.enemy;
  if (!enemy.IsActive() || !enemy.combat->isAlive()) return;

  const float dist = glm::length(enemy.transform->getPosition()
                                 - m_player.transform->getPosition());
  if (dist < k_lockOnRange) {
    lockOn.Lock(*enemy.transform, *enemy.combat);
    LOG_INFO("[Player] Locked on to enemy at dist={:.1f}m", dist);
  }
}

void PlayerControllerSystem::tryDodge(const glm::vec3& toTarget,
                                      const glm::vec3& strafeRight) {
  const InputManager& input = m_deps.input;
  const glm::vec3 inputDir = input.getWorldMoveDir();
  const bool standstill = glm::length(inputDir) <= 0.001f;
  const bool locked = m_player.lockOn.IsLocked();

  DodgeDir dir = DodgeDir::Backward;
  if (!standstill && !locked) {
    dir = DodgeDir::Forward; // turn to face the input, then roll forward
  } else if (!standstill) {
    glm::vec3 lockedDir(0.0f);
    if (input.isHeld(InputAction::MoveForward)) lockedDir += toTarget;
    if (input.isHeld(InputAction::MoveBack))    lockedDir -= toTarget;
    if (input.isHeld(InputAction::MoveRight))   lockedDir += strafeRight;
    if (input.isHeld(InputAction::MoveLeft))    lockedDir -= strafeRight;

    if (glm::length(lockedDir) > 0.001f) {
      lockedDir = glm::normalize(lockedDir);
      const float dot = glm::dot(toTarget, lockedDir);
      const float crossY = glm::cross(lockedDir, toTarget).y;
      const float angle = glm::degrees(std::atan2(crossY, dot));

      if      (angle >  -22.5f && angle <=  22.5f)  dir = DodgeDir::Forward;
      else if (angle >   22.5f && angle <=  67.5f)  dir = DodgeDir::ForwardRight;
      else if (angle >   67.5f && angle <= 112.5f)  dir = DodgeDir::Right;
      else if (angle >  112.5f && angle <= 157.5f)  dir = DodgeDir::BackwardRight;
      else if (angle >  157.5f || angle <= -157.5f) dir = DodgeDir::Backward;
      else if (angle > -157.5f && angle <= -112.5f) dir = DodgeDir::BackwardLeft;
      else if (angle > -112.5f && angle <= -67.5f)  dir = DodgeDir::Left;
      else                                          dir = DodgeDir::ForwardLeft;
    }
  }

  auto& params = m_player.animator->getParams();
  params.setInt("dodgeDir", static_cast<int>(dir));

  const glm::vec3 up(0.0f, 1.0f, 0.0f);
  if (standstill)  m_player.dodgeFacingQuat = m_player.transform->getRotation();
  else if (locked) m_player.dodgeFacingQuat = glm::quatLookAt(-toTarget, up);
  else             m_player.dodgeFacingQuat = glm::quatLookAt(-inputDir, up);

  params.setTrigger(standstill ? "backstep" : "dodge");
}

void PlayerControllerSystem::updateLocomotion(const glm::vec3& move,
                                              const glm::vec3& toTarget,
                                              const glm::vec3& strafeRight, float dt) {
  auto& motion = m_player.motion;
  auto& params = m_player.animator->getParams();
  const InputManager& input = m_deps.input;
  const bool locked = m_player.lockOn.IsLocked();
  const bool moving = glm::length(move) > 0.001f;
  const bool sprinting = input.isHeld(InputAction::Sprint);

  if (moving) {
    motion.moveDir = glm::normalize(move);
    motion.moveSpeed = sprinting ? m_deps.tuning.sprintSpeed : m_deps.tuning.walkSpeed;
  } else {
    motion.moveDir = glm::vec3(0.0f);
    motion.moveSpeed = 0.0f;
  }

  params.setBool("isLockedOn", locked);

  if (locked) {
    const float speed = input.getMoveSpeed(); // 0, 1 or 2
    const float targetX = moving ? glm::dot(move, strafeRight) * speed : 0.0f;
    const float targetZ = moving ? glm::dot(move, toTarget) * speed : 0.0f;
    motion.smoothMoveX = glm::mix(motion.smoothMoveX, targetX, k_locoParamSmoothing * dt);
    motion.smoothMoveZ = glm::mix(motion.smoothMoveZ, targetZ, k_locoParamSmoothing * dt);
    params.setFloat("moveX", motion.smoothMoveX);
    params.setFloat("moveZ", motion.smoothMoveZ);
  } else {
    params.setFloat("moveSpeed", moving ? (sprinting ? 2.0f : 1.0f) : 0.0f);
  }
}
