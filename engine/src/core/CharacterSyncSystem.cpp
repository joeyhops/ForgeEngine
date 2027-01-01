#include <forge/CharacterSyncSystem.h>
#include <forge/Animator.h>
#include <forge/AssetManager.h>
#include <forge/CharacterController.h>
#include <forge/CombatComponent.h>
#include <forge/EquipmentComponent.h>
#include <forge/Transform.h>

namespace forge {

void CharacterSyncSystem::UpdateSystem(UpdateStage stage, float dt) {
  // 1. What did physics put out?
  m_refs.controller.syncTransform();

  // 2. Weapon follows the handbone which follows the transform
  m_refs.equipment.update(
    m_refs.transform.getModelMatrix(),
    m_refs.animator.getGlobalTransforms(),
    m_refs.model
  );

  // 3. Body pos for hit test. Facing was set in PrePhys by whoever 
  // controls this char (PlayerMotorSystem or AIComponent)
  m_refs.combat.setWorldData(m_refs.transform.getPosition(),
                             m_refs.combat.getWorldForward());

  // 4. Is a hitbox active this frame? and where is it this frame?
  m_refs.combat.sampleEvents();
  m_refs.combat.buildWorldCapsules(
    m_refs.equipment.getWeaponTransform(EquipmentComponent::RIGHT_HAND));
}

}
