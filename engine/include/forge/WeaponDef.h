#pragma once
#include <forge/AttackData.h>
#include <forge/MaterialDefinition.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include <optional>
#include <string>
#include <unordered_map>

namespace forge {

// WeaponDef is a pure data struct
// Instances are owned by asset manager (loaded from weapons/<id>/<id>.weapon.json) and
// reffed by a non-owning pointer elsewhere
//
// AttachBone and hitboxBone must exactly match a bone name present
// in the character skeleton. CombatSystem reads this string to look
// up the bone index in m_globalTransform when positioning the hitbox
struct WeaponDef {
  std::string id;
  std::string manifestPath;
  std::string meshPath;
  std::optional<MaterialDefinition> material;
  std::string boneAttach;
  std::unordered_map<std::string, AttackData> attacks;

  glm::mat4 meshOffset = glm::mat4(1.0f);

  std::string movesetId;
  std::string weaponArtId;
};

}
