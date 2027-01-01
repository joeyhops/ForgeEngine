#pragma once
#include <forge/Mesh.h>
#include <forge/SkinnedMesh.h>
#include <forge/SkinnedVertex.h>
#include <forge/Bone.h>
#include <forge/AnimationClip.h>
#include <forge/Texture.h>
#include <forge/Shader.h>
#include <forge/Material.h>
#include <forge/WeaponDef.h>
#include <forge/MovesetDef.h>
#include <string>
#include <memory>
#include <unordered_map>
#include <vector>

namespace forge {

// Static Mesh
struct ModelData {
  struct SubMesh {
    std::shared_ptr<Mesh> mesh;
    Material material;
    std::string name; // Assimp material name, used for multi-material sidecar keys
  };

  std::vector<SubMesh> subMeshes;

  std::shared_ptr<Mesh> mesh;
  std::shared_ptr<Texture> texture; // Nullptr if no texture

  std::vector<glm::vec3> positions;
  std::vector<uint32_t> indices;

  bool hasTexture() const { return texture != nullptr; }
  bool hasPhysicsData() const { return !positions.empty() && !indices.empty(); }
  bool hasRenderData() const { return !subMeshes.empty(); }
};

// Skinned Mesh
// Contains everything needed to make an animaor: the gpu mesh, the bone hierarchy and optional texture

struct SkinnedModelData {
  std::shared_ptr<SkinnedMesh> mesh;
  std::vector<Bone> skeleton; // Full bone hierarchy, parent indices set
  Material material;

  bool valid() const { return mesh != nullptr && !skeleton.empty(); }
};


class AssetManager {
public:
  static void setAssetRoot(const std::string& root);
  static const std::string& getAssetRoot();
  static std::string resolvePath(const std::string& relativePath);
  // the reverse: strips the asset root if it starts with it
  static std::string toAssetPath(const std::string& path);

  // Shaders
  // Key is "vert_path|frag_path"
  static std::shared_ptr<Shader> loadShader(
    const std::string& vertPath,
    const std::string& fragPath
  );

  // Static meshes
  static ModelData loadModel(const std::string& path);
  // The weapons mesh with material from manifest applied. two weapons
  // can share a mesh and look different. returns an empty model when the weapon
  // has no mesh
  static ModelData loadWeaponModel(const WeaponDef& def);

  //Skinned mesh loading
  // Loads mesh geometry + skeleton from a GLB/FBX that contains an armature
  // Does NOT apply aiProcess_PreTransformVertices.
  static SkinnedModelData loadSkinnedModel(const std::string& path);

  // Animation clip
  // Load a single animation from a file
  static std::shared_ptr<AnimationClip> loadAnimationClip(
    const std::string& path,
    const std::string& clipName,
    const std::string& taeKey = ""
  );
  // <clip folder>/tae/<taeKey, or the clips file name>.tae.json
  // the one place that knows this rule. The editor and content tests call it too.
  static std::string taeSidecarPath(const std::string& clipPath, const std::string& taeKey = "");

  // Textures
  static std::shared_ptr<Texture> loadTexture(const std::string& path);
  static std::shared_ptr<Texture> loadTextureAbsolute(const std::string& absPath);

  static std::shared_ptr<Texture> loadMapTexture(const std::string& bareName);
  static std::shared_ptr<Texture> loadMapNormalTexture(const std::string& bareName);
  static std::shared_ptr<Texture> loadMapRoughnessTexture(const std::string& bareName);
  static std::shared_ptr<Texture> loadMapMetallicTexture(const std::string& bareName);
  static std::shared_ptr<Texture> loadMapAOTexture(const std::string& bareName);

  // Load weapon defs
  // reads *.weapon.json file from weapons dir and populates internal def table. Paths inside a
  // weapons manifest are relative to the manifests own folder.
  // Called once at startup. Dir is relative to the asset root.
  static void loadWeaponDefs(const std::string& dir = "weapons");

  // returns nullptr if weaponId is not found. Does not log, caller logs
  static const WeaponDef* getWeaponDef(const std::string& weaponId);

  // Load Moveset defs - reads every *.moveset.json under dir 
  static void loadMovesetDefs(const std::string& dir = "anim");
  static const MovesetDef* getMovesetDef(const std::string& movesetId);

  // Parse a .mat.json at relativePath. returns nullptr if the file is absent or malformed
  static std::shared_ptr<Material> loadMaterial(const std::string& relativePath);
  // Looks for <meshRelativePath>.mat.json sidecar
  // returns nullptr if no sidecar exists
  static std::shared_ptr<Material> loadMaterialForMesh(const std::string& meshRelativePath);
  // Load material for trenchbroom surface name
  static std::shared_ptr<Material> loadMaterialForTBTexture(const std::string& bareName);

  static const std::unordered_map<std::string, WeaponDef>& getAllWeaponDefs();
  static const std::unordered_map<std::string, MovesetDef>& getAllMovesetDefs();

  // Release everything - call on shutdown or scene change
  static void clear();
  static void printStats();

private:
  static std::string s_assetRoot;
  static std::unordered_map<std::string, ModelData> s_models;
  static std::unordered_map<std::string, SkinnedModelData> s_skinnedModels;
  static std::unordered_map<std::string, std::shared_ptr<AnimationClip>> s_clips;
  static std::unordered_map<std::string, std::shared_ptr<Shader>> s_shaders;
  static std::unordered_map<std::string, std::shared_ptr<Texture>> s_textures;
  static std::unordered_map<std::string, WeaponDef> s_weaponDefs;
  static std::unordered_map<std::string, MovesetDef> s_movesetDefs;
  static std::unordered_map<std::string, std::shared_ptr<Material>> s_materials;
};

}
