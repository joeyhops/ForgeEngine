#pragma once

#include "PlayerEntity.h"
#include "EnemyEntity.h"
#include "GameFlowSystem.h"
#include "GameSystems.h"
#include "InputManager.h"
#include "InputBuffer.h"
#include "LevelTypes.h"

#include <forge/Application.h>
#include <forge/AssetManager.h>
#include <forge/Shader.h>
#include <forge/Camera.h>
#include <forge/ThirdPersonCamera.h>
#include <forge/Transform.h>
#include <forge/RigidBodyComponent.h>
#include <forge/CombatComponent.h>
#include <forge/LevelLoader.h>
#include <forge/TriggerVolume.h>
#include <forge/WeaponDef.h>
#include <forge/HitboxTypes.h>
#include <forge/map/MapScene.h>
#include <forge/map/EntityAssembler.h>

#include <stb_truetype.h>

#include <memory>
#include <unordered_map>
#include <utility>
#include <vector>

class ForgeGame : public forge::Application {
public:
  ForgeGame();
  void setInitialMap(const std::string& mapName) { m_initialMap = mapName; }

protected:
  void onInit() override;
  void onRender() override;
  void onShutdown() override;

private:
  std::string m_initialMap = "bonfire";
  std::string m_pendingLevel; // set by Lua's loadLevel, applied at the start of a frame

  void setupLevel(const std::string& levelName = "level_01");
  void setupScripts();
  void setupSystems();
  void applyPendingLevel();
  void respawnPlayer();
  void registerEntityFactories();
  void spawnWeaponPickup(const glm::vec3& pos, const std::string& weaponId, bool respawns);

  void renderScene();
  void renderDebugOverlays();
  void renderHUD();
  void renderDeathOverlay();

  std::vector<forge::MapRenderObject> buildRenderObjects(const forge::EntityGeometry& geom);
  
  void initHUD();
  void drawHUDRect(float x, float y, float w, float h,
                   float r, float g, float b, float a);
  void drawHUDBar(float x, float y, float w, float h,
                  float fill, float r, float g, float b);
  void drawHUDText(float x, float y, float pixelHeight,
                   const char* text, float r, float g, float b, float a);

  // Rendering
  std::shared_ptr<forge::Shader> m_hudShader;
  std::shared_ptr<forge::Shader> m_hudTextShader;
  
  std::unique_ptr<forge::Camera> m_camera;
  std::unique_ptr<forge::ThirdPersonCamera> m_tpCamera;
  
  unsigned int m_hudVAO = 0;
  unsigned int m_hudVBO = 0;
  unsigned int m_textVAO = 0;
  unsigned int m_textVBO = 0;
  unsigned int m_fontAtlasTexture = 0;

  static constexpr int k_fontAtlasW = 512;
  static constexpr int k_fontAtlasH = 512;
  static constexpr int k_fontFirstChar = 32; // ascii space
  static constexpr int k_fontNumChars = 96; // space - tilde

  stbtt_bakedchar m_glyphData[96]; // one entry per baked char

  PlayerEntity m_player;
  EnemyEntity m_enemy;
  InputManager m_input;
  InputBuffer m_buffer;

  std::vector<BonfireVolume> m_bonfires;
  std::vector<WeaponPickup> m_weaponPickups;

  // Level geometry
  std::unique_ptr<forge::Transform> m_levelTransform; 
  std::unique_ptr<forge::RigidBodyComponent> m_levelPhysicsBody; // Collision
  forge::LevelData m_levelData; // parsed entities

  std::vector<std::unique_ptr<forge::TriggerVolume>> m_triggerVolumes;

  std::unique_ptr<forge::MapScene> m_mapScene;
  forge::EntityAssembler m_assembler;
  std::vector<forge::EntityInstance> m_mapEntities;
  std::vector<std::pair<forge::ModelData, glm::mat4>> m_staticProps;

  glm::vec3 m_lastBonfirePos = { 0.0f, 1.0f, 0.0f }; // updated on bonfire rest

  static constexpr const char* k_saveFilePath = "saves/flags.json";

  MovementTuning m_tuning; // Lua changes this through setPlayerWalkSpeed and friends

  forge::ScopedSubscription m_restSubscription;
  forge::ScopedSubscription m_scriptSubscription;

  // World systems. Keep this below everything they refer to: members are destroyed
  // in reverse order, so the systems go first
  std::vector<std::unique_ptr<forge::IEntitySystem>> m_worldSystems;

  // Kept because rendering reads them. Owned by m_worldSystems
  GameFlowSystem* m_gameFlow = nullptr;
  DamageNumberSystem* m_damageNumbers = nullptr;
  HitFlashSystem* m_hitFlash = nullptr;
  HitboxTrailSystem* m_hitboxTrails = nullptr;

  template<typename TSystem, typename... Args>
  TSystem* addWorldSystem(int order, Args&&... args) {
    auto system = std::make_unique<TSystem>(std::forward<Args>(args)...);
    TSystem* raw = system.get();
    m_worldSystems.push_back(std::move(system));
    getScheduler().AddWorldSystem(*raw, order);
    return raw;
  }
};
