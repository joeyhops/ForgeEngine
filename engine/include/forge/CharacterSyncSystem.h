#pragma once
#include <forge/EntitySystem.h>

namespace forge{

class Animator;
class CharacterController;
class CombatComponent;
class EquipmentComponent;
class Transform;
struct SkinnedModelData;

// After physic, bring everything that hangs off capsule up to date, in
// dependency order: capsule -> transform -> weapon -> hitbox
// Must run after AnimationSystem on the same entity (needs final bone transforms).
class CharacterSyncSystem : public IEntitySystem {
public:
  struct Refs {
    CharacterController& controller;
    Transform& transform;
    Animator& animator;
    EquipmentComponent& equipment;
    CombatComponent& combat;
    const SkinnedModelData& model;    
  };

  explicit CharacterSyncSystem(const Refs& refs) : m_refs(refs) {}

  const char* Name() const override { return "CharacterSync"; }
  bool WantsStage(UpdateStage stage) const override { return stage == UpdateStage::PostPhysics; }
  void UpdateSystem(UpdateStage stage, float dt) override;

private:
  Refs m_refs;
};

}
