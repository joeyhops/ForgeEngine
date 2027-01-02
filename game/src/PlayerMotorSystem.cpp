#include "PlayerMotorSystem.h"
#include "PlayerEntity.h"

#include <forge/Logger.h>
#include <forge/PhysicsWorld.h>
#include <forge/RootMotionPayload.h>

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

using forge::AnimEventReader;
using forge::AnimEventType;

void PlayerMotorSystem::UpdateSystem(forge::UpdateStage, float dt) {
  auto& motion = m_player.motion;
  const std::string state = m_player.animator->getCurrentStateName();
  readAnimEvents(state);

  const bool alive = m_player.combat->isAlive();
  if (!alive) motion.moveDir = glm::vec3(0.0f); // last frames intent died with us

  const bool dodging = (state == "Dodging" || state == "Backstep");
  const bool useRootMotion = dodging || motion.rmOverride
    || ((!alive || state == "Locomotion") && m_player.animator->isRootMotionActive());

  // Face first: root motion is authored in the character's local space
  if (dodging) {
    m_player.transform->setRotation(m_player.dodgeFacingQuat);
    m_player.forward = m_player.dodgeFacingQuat * PlayerEntity::k_modelForward;
  }

  // setWalkDirection is applied once per 1/60 s Bullet substep. Root motion is
  // metres per frame, so rescale it to metres per substep.
  const float perStep = forge::PhysicsWorld::k_fixedStep;
  glm::vec3 displacement = useRootMotion
    ? computeRootDelta() * (perStep / dt)
    : motion.moveDir * motion.moveSpeed * perStep;

#ifdef FORGE_DEBUG
  {
    glm::vec3 rawDelta(0.0f); // before the payload's axis mask and scale
    if (useRootMotion)
      rawDelta = m_player.transform->getRotation()
               * (m_player.animator->getRootMotionDelta() * m_player.transform->getScale().x);
    m_player.animator->debugger().PushSample(
      m_player.transform->getPosition(), rawDelta, useRootMotion);
  }
#endif

  if (!dodging && alive) turn(dt);

  m_player.controller->setWalkDirection(displacement);
  m_player.combat->setWorldData(m_player.transform->getPosition(), m_player.forward);
}

void PlayerMotorSystem::readAnimEvents(const std::string& state) {
  auto& motion = m_player.motion;
  const auto& sampled = m_player.animator->sampledEvents();

  // An interrupted clip never reaches its RootMotionEnd / RestorePhysics / UnlockInput.
  // Leaving a state releases whatever that state had latched
  if (state != motion.prevAnimState) {
    motion.prevAnimState = state;
    m_player.releaseAnimLatches();
    motion.events = {}; // so a window open on both sides of the change opens again
    return;
  }
  motion.events.refresh(sampled);

  if (motion.events.openedType(AnimEventType::RootMotionBegin))
    beginRootMotion(AnimEventReader::strongest(sampled, AnimEventType::RootMotionBegin)->payload);

  if (motion.events.activeType(AnimEventType::RootMotionScale)) {
    const std::string& payload =
      AnimEventReader::strongest(sampled, AnimEventType::RootMotionScale)->payload;
    float scale = 0.0f;
    if (forge::ParseFloatStrict(payload, scale)) motion.rmScale = scale;
    else LOG_WARN("[RM] Malformed RootMotionScale payload '{}' - ignored", payload);
  }

  if (motion.events.activeType(AnimEventType::RootMotionEnd)) endRootMotion();

  if (motion.events.activeType(AnimEventType::SetKinematic))
    m_player.controller->setGravity(0.0f);
  if (motion.events.activeType(AnimEventType::RestorePhysics))
    m_player.controller->setGravity(PlayerEntity::k_gravity);

  if (motion.events.activeType(AnimEventType::LockInput))   m_player.inputLocked = true;
  if (motion.events.activeType(AnimEventType::UnlockInput)) m_player.inputLocked = false;
}

void PlayerMotorSystem::beginRootMotion(const std::string& payload) {
  forge::RootMotionParams params; // defaults: scale 1, axes xz
  if (!forge::ParseRootMotionPayload(payload, params))
    LOG_WARN("[RM] Malformed RootMotionBegin payload '{}' - bad tokens use defaults", payload);

  auto& motion = m_player.motion;
  motion.rmOverride = true;
  motion.rmScale = params.scale;
  motion.rmAxes = params.axes;

  LOG_INFO("[RM] RootMotionBegin scale={:.2f} axes={}{}{} maxVel={}", motion.rmScale,
           motion.rmAxes.x ? "x" : "", motion.rmAxes.y ? "y" : "", motion.rmAxes.z ? "z" : "",
           params.maxVelocity ? std::to_string(*params.maxVelocity) : std::string("none"));
}

void PlayerMotorSystem::endRootMotion() {
  auto& motion = m_player.motion;
  motion.rmOverride = false;
  motion.rmScale = 1.0f;
  motion.rmAxes = { true, false, true };
}

glm::vec3 PlayerMotorSystem::computeRootDelta() const {
  const auto& motion = m_player.motion;
  glm::vec3 local = m_player.animator->getRootMotionDelta()
                  * m_player.transform->getScale().x;
  if (motion.rmOverride) {
    if (!motion.rmAxes.x) local.x = 0.0f;
    if (!motion.rmAxes.y) local.y = 0.0f;
    if (!motion.rmAxes.z) local.z = 0.0f;
    local *= motion.rmScale;
  }
  return m_player.transform->getRotation() * local;
}

void PlayerMotorSystem::turn(float dt) {
  const float rate = m_player.lockOn.IsLocked() ? k_lockOnTurnRate : k_turnRateDeg;

  // quatLookAt points -Z at its argument. The model looks down +Z at rest, so negate
  const glm::quat target = glm::quatLookAt(-m_player.motion.facingTarget,
                                           glm::vec3(0.0f, 1.0f, 0.0f));
  const glm::quat current = m_player.transform->getRotation();

  const float angle = glm::angle(glm::inverse(current) * target);
  const float maxAngle = glm::radians(rate * dt);
  const float t = (angle > 0.001f) ? glm::min(1.0f, maxAngle / angle) : 1.0f;

  const glm::quat rotation = glm::slerp(current, target, t);
  m_player.transform->setRotation(rotation);
  m_player.forward = rotation * PlayerEntity::k_modelForward;
}
