#pragma once
#include <forge/AnimEventReader.h>

#include <glm/glm.hpp>

#include <string>

// Per-frame movement state for the player.
// PlayerControllerSystem writes intent, PlayerMotorSystem consumes it.
// Assigning a fresh PlayerMotion resets everything.
struct PlayerMotion {
  // Intent
  glm::vec3 moveDir = { 0.0f, 0.0f, 0.0f };       // unit or zero
  float moveSpeed = 0.0f;                         // m/s
  glm::vec3 facingTarget = { 0.0f, 0.0f, -1.0f }; // desired forward
  float smoothMoveX = 0.0f;                       // smoothed strafe params
  float smoothMoveZ = 0.0f;

  // Root motion override, latched between RootMotionBegin and RootMotionEnd
  bool rmOverride = false;
  float rmScale = 1.0f;
  glm::bvec3 rmAxes = { true, false, true };

  // Edges on the player's animation events, and the state they belong to.
  // Latches are released when the state changes.
  forge::AnimEventReader events;
  std::string prevAnimState;
};

// Lua can change these at runtime (setPlayerWalkSpeed and friends)
struct MovementTuning {
  float walkSpeed = 5.0f;
  float sprintSpeed = 10.0f;
};
