#pragma once
#include <forge/EntitySystem.h>
#include <forge/PhysicsWorld.h>

namespace forge {

// Steps Bullet in the physics stage. An adapter, so PhysicsWorld itself
// stays usable without a scheduler (tests step it directly).
class PhysicsSystem : public IEntitySystem {
public:
  explicit PhysicsSystem(PhysicsWorld& world) : m_world(world) {}

  const char* Name() const override { return "Physics"; }
  bool WantsStage(UpdateStage stage) const override { return stage == UpdateStage::Physics; }
  void UpdateSystem(UpdateStage, float dt) override { m_world.step(dt); }

private:
  PhysicsWorld& m_world;
};

}
