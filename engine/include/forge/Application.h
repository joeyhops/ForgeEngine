#pragma once
#include <forge/SystemScheduler.h>

#include <bitset>
#include <memory>
struct GLFWwindow;

namespace forge {

class PhysicsWorld;
class PhysicsSystem;
class LuaState;
class CombatSystem;
class FlagManager;
class DebugUI;
class Renderer;

class Application {

public:
  Application(int width, int height, const char* title);
  virtual ~Application();

  // Should only ever be one Application
  Application(const Application&) = delete;
  Application& operator=(const Application&) = delete;

  // Runs main loop, calls virtual hooks each frame
  void run();

  // System accessors - Game subclass uses these in onInit
  PhysicsWorld& getPhysics();
  LuaState& getLua();
  CombatSystem& getCombat(); 
  FlagManager& getFlags(); 
  DebugUI& getDebugUI();
  Renderer& getRenderer();
  SystemScheduler& getScheduler() { return m_scheduler; }
  PhysicsSystem& getPhysicsSystem();

  GLFWwindow* getWindow() const; 
  int getWidth() const; 
  int getHeight() const; 
  float getTotalTime() const; 

  // Input polling helpers
  bool isKeyDown(int glfwKey) const;
  bool isKeyPressed(int glfwKey) const; // True only on first frame of press

protected:
  // Override these in actual game
  virtual void onInit() = 0; // Setup scene, entities, scripts
  // Once per rendered frame, before staged systems; Only for tools
  // Gameplay belongs in systems.
  virtual void onUpdate(float /*dt*/) {} 
  virtual void onRender() = 0; // Submit draw calls
  virtual void onShutdown() = 0; // Release game resources

  void initRenderer(const std::string& assetRoot);
private:
  void initWindow();
  void initSystems();
  void snapshotKeys();
  void shutdownSystems();

  int m_frameCount = 0;
  GLFWwindow* m_window = nullptr;
  int m_width, m_height;
  float m_totalTime = 0.0f;
  bool m_running = false;

  // Key states, sampled once per frame so any number of callers see the same edge
  static constexpr int KEY_COUNT = 512;
  std::bitset<KEY_COUNT> m_currKeys;
  std::bitset<KEY_COUNT> m_prevKeys;

  static constexpr float k_minFrameDt = 0.0001f;
  static constexpr float k_maxFrameDt = 0.1f;

  //Engine Systems - Owned here, accessed via getters
  std::unique_ptr<PhysicsWorld> m_physics;
  std::unique_ptr<LuaState> m_lua;
  std::unique_ptr<CombatSystem> m_combat;
  std::unique_ptr<FlagManager> m_flags;
  std::unique_ptr<DebugUI> m_debugUI;
  std::unique_ptr<Renderer> m_renderer;
  std::unique_ptr<PhysicsSystem> m_physicsSystem;
  SystemScheduler m_scheduler;
};

}
