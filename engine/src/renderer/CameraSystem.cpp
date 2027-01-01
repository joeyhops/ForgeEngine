#include <forge/CameraSystem.h>
#include <forge/LockOn.h>
#include <forge/Logger.h>
#include <forge/ThirdPersonCamera.h>

namespace forge {

void CameraSystem::UpdateSystem(UpdateStage, float) {
  if (m_lockOn.IsLocked() && !m_lockOn.targetCombat->isAlive()) {
    m_lockOn.Release();
    LOG_INFO("[Camera] Lock-on released - target dead");
  }

  if (m_lockOn.IsLocked()) {
    m_lockOn.Refresh();
    m_camera.setLockOnTarget(m_lockOn.point);
  } else {
    m_camera.clearLockOnTarget();
  }

  m_camera.update(m_follow.getPosition());
}

}
