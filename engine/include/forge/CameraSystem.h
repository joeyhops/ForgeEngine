#pragma once
#include <forge/EntitySystem.h>

namespace forge {

class ThirdPersonCamera;
class Transform;
struct LockOnState;

// Follows one character at the end of the frame, once everything has moved.
class CameraSystem : public IEntitySystem {
public:
  CameraSystem(ThirdPersonCamera& camera, const Transform& follow, LockOnState& lockOn)
    : m_camera(camera), m_follow(follow), m_lockOn(lockOn) {}

  const char* Name() const override { return "Camera"; }
  bool WantsStage(UpdateStage stage) const override { return stage == UpdateStage::FrameEnd; }
  void UpdateSystem(UpdateStage stage, float dt) override;

private:
  ThirdPersonCamera& m_camera;
  const Transform& m_follow;
  LockOnState& m_lockOn;
};

}
