#pragma once
#include <forge/CombatComponent.h>
#include <forge/Transform.h>

#include <glm/glm.hpp>

namespace forge {

// Who a character is locked on to. Owned by the character doing the locking.
// Whoever deactivates or destroys the target must Release() first.
struct LockOnState {
  static constexpr float k_pointHeight = 1.0f; // metres above the target's feet

  const Transform* target = nullptr;
  const CombatComponent* targetCombat = nullptr;
  glm::vec3 point = { 0.0f, 0.0f, 0.0f }; // chest position, refreshed each frame

  bool IsLocked() const { return target != nullptr; }

  void Lock(const Transform& t, const CombatComponent& c) {
    target = &t;
    targetCombat = &c;
    Refresh();
  }
  void Release() { target = nullptr; targetCombat = nullptr; }
  void Refresh() {
    if (target) point = target->getPosition() + glm::vec3(0.0f, k_pointHeight, 0.0f);
  }
};

}
