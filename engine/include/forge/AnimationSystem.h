#pragma once
#include <forge/Animator.h>
#include <forge/EntitySystem.h>

namespace forge {

// Runs the two halves of Phase 22's evaluation on either side of physics:
//    Pre-physics: graph update, events, root motion delta, pose
//    Post-Physics: post-physics tasks, global transforms, skinning palette
class AnimationSystem : public IEntitySystem {
public:
  explicit AnimationSystem(Animator& animator) : m_animator(animator) {}

  const char* Name() const override { return "Animation"; }
  bool WantsStage(UpdateStage stage) const override {
    return stage == UpdateStage::PrePhysics || stage == UpdateStage::PostPhysics;  
  }

  void UpdateSystem(UpdateStage stage, float dt) override {
    if (stage == UpdateStage::PrePhysics) m_animator.updatePrePhysics(dt);
    else m_animator.updatePostPhysics();
  }

private:
  Animator& m_animator;
};

}
