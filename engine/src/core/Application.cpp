#include "forge/SystemScheduler.h"
#include <forge/Application.h>
#include <forge/Logger.h>
#include <forge/PhysicsWorld.h>
#include <forge/LuaState.h>
#include <forge/CombatSystem.h>
#include <forge/FlagManager.h>
#include <forge/DebugUI.h>
#include <forge/Renderer.h>
#include <forge/DebugDraw.h>
#include <forge/PhysicsSystem.h>

#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <cstring>
#include <cassert>

namespace forge {

#ifdef FORGE_DEBUG
static void GLAPIENTRY onGLMessage(GLenum, GLenum type, GLuint id, GLenum severity,
                                   GLsizei, const GLchar* message, const void*) {
  if (severity == GL_DEBUG_SEVERITY_NOTIFICATION) return; // buffer placement chatter
  if (type == GL_DEBUG_TYPE_ERROR) LOG_ERROR("[GL] {} ({})", message, id);
  else LOG_WARN("[GL] {} ({})", message, id);
}
#endif

// Getters
PhysicsWorld& Application::getPhysics() { return *m_physics; }
LuaState& Application::getLua() { return *m_lua; }
CombatSystem& Application::getCombat() { return *m_combat; }
FlagManager& Application::getFlags() { return *m_flags; }
DebugUI& Application::getDebugUI() { return *m_debugUI; }
PhysicsSystem& Application::getPhysicsSystem() { return *m_physicsSystem; }

Renderer& Application::getRenderer() {
  assert(m_renderer && "getRenderer() called before initRenderer()");
  return *m_renderer;
}

GLFWwindow* Application::getWindow() const { return m_window; }
int Application::getWidth() const { return m_width; }
int Application::getHeight() const { return m_height; }
float Application::getTotalTime() const { return m_totalTime; }

Application::Application(int width, int height, const char* title)
  : m_width(width), m_height(height)
{
  initWindow();
  initSystems();
  m_running = true;
}

Application::~Application() {
  shutdownSystems();
}

void Application::initWindow() {
  if (!glfwInit())
    throw std::runtime_error("Failed to initialize GLFW");

  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
#ifdef __APPLE__
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#else
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
#endif
#ifdef __linux__
  glfwWindowHint(GLFW_PLATFORM, GLFW_PLATFORM_X11);
#endif
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef FORGE_DEBUG
  glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

  m_window = glfwCreateWindow(m_width, m_height, "Forge Engine", nullptr, nullptr);
  if (!m_window) { glfwTerminate(); throw std::runtime_error("Failed to created window"); }

  glfwMakeContextCurrent(m_window);
  glfwSwapInterval(1);

  if (glewInit() != GLEW_OK)
    throw std::runtime_error("Failed to initialize GLEW");

#ifdef FORGE_DEBUG
  // Null on macOS, which stops at GL 4.1
  if (glDebugMessageCallback) {
    glEnable(GL_DEBUG_OUTPUT);
    glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); // so a breakpoint shows the offending call
    glDebugMessageCallback(onGLMessage, nullptr);
  }
#endif

  glEnable(GL_DEPTH_TEST);

  LOG_INFO("Window created - {}x{}", m_width, m_height);
  LOG_INFO("OpenGL: {}", (const char*)glGetString(GL_VERSION));
  LOG_INFO("GPU: {}", (const char*)glGetString(GL_RENDERER));
}

void Application::initSystems() {
  m_physics = std::make_unique<PhysicsWorld>();
  m_lua = std::make_unique<LuaState>();
  m_combat = std::make_unique<CombatSystem>();
 // m_combat->setPhysicsWorld(m_physics.get());
  m_combat->setLuaState(m_lua.get());
  m_flags = std::make_unique<FlagManager>();

  m_physicsSystem = std::make_unique<PhysicsSystem>(*m_physics);
  m_physicsSystem->SetGates(static_cast<GateMask>(
    k_gateRunOnly | GateBit(FrameGate::Sequence)));
  m_scheduler.AddWorldSystem(*m_physicsSystem, k_orderPhysics);
  m_scheduler.AddWorldSystem(*m_combat, k_orderCombat);

  // ImGui - must come after OpenGL context is live (initWindow has ran)
  m_debugUI = std::make_unique<DebugUI>();
  m_debugUI->init(m_window);
  m_debugUI->setCombatSystem(m_combat.get());
  m_debugUI->setFlagManager(m_flags.get());
  m_debugUI->setLuaState(m_lua.get());
  m_debugUI->setScheduler(&m_scheduler);
  LOG_INFO("Engine systems initialized");
}

void Application::initRenderer(const std::string& assetRoot) {
  m_renderer = std::make_unique<Renderer>(assetRoot);
  DebugDraw::init(m_renderer->getDebugLineShader());
  m_debugUI->setLightEnvironment(&m_renderer->getLights());
  LOG_INFO("[Application] Renderer initialized");
}

void Application::shutdownSystems() {
  // ImGui first - no deps on any other systems
  if (m_debugUI) { m_debugUI->shutdown(); m_debugUI.reset(); }
  DebugDraw::shutdown();
  // Shutdown order matters - Lua first (Lua may reference other systems)
  m_lua.reset();
  m_combat.reset();
  m_physicsSystem.reset();
  m_physics.reset();
  m_flags.reset();
  m_renderer.reset();

  if (m_window) { glfwDestroyWindow(m_window); m_window = nullptr; }
  glfwTerminate();
}

namespace {

constexpr float k_tick = PhysicsWorld::k_fixedStep; // 1/60s
constexpr int k_maxTicksPerFrame = 6;

float snapToRefresh(float dt) {
  constexpr float k_tolerance = 0.0005f;
  for (float target : { 1.0f / 120.0f, 1.0f / 60.0f, 1.0f / 30.0f })
    if (std::abs(dt - target) < k_tolerance) return target;
  return dt;
}

}

void Application::run() {
  // Call init where it is actually initialized
  onInit();
  m_scheduler.FlushLifecycle();
  auto lastTime = std::chrono::high_resolution_clock::now();
  float accumulator = 0.0f;

  while (m_running && !glfwWindowShouldClose(m_window)) {
    auto now = std::chrono::high_resolution_clock::now();
    float dt = std::chrono::duration<float>(now - lastTime).count();
    lastTime = now;
    // A breakpoint, a window drag or a level load must not reach gameplay as one giant
    // step. The lower bound protects divisions by dt (root motion in applyMovement)
    dt = std::clamp(dt, k_minFrameDt, k_maxFrameDt);
    m_totalTime += dt;

    glfwPollEvents();
    snapshotKeys();

    if (isKeyDown(GLFW_KEY_ESCAPE)) m_running = false;

    if (m_frameCount++ == 0) {
      glfwSwapBuffers(m_window);
      lastTime = std::chrono::high_resolution_clock::now();
      continue;
    }
    onUpdate(dt);
    accumulator += snapToRefresh(dt);
    int ticks = 0;
    while (accumulator >= k_tick && ticks < k_maxTicksPerFrame) {
      m_scheduler.RunFrame(k_tick);
      accumulator -= k_tick;
      ++ticks;
    }
    if (ticks == k_maxTicksPerFrame) accumulator = 0.0f;
    // build ImGui panels for this frame (must come before onRender so
    // the game can push its own panels in onRender if needed later)
    m_debugUI->begin(dt);
    onRender();
    //Flush ImGui draw data on top of scene
    m_debugUI->end();

    glfwSwapBuffers(m_window);
  }
  // ForgeGame still exists here
  onShutdown();
}

void Application::snapshotKeys() {
  static_assert(GLFW_KEY_LAST < KEY_COUNT);
  m_prevKeys = m_currKeys;
  // glfwGetKey only accepts named keys, and the first one is SPACE
  for (int key = GLFW_KEY_SPACE; key <= GLFW_KEY_LAST; ++key)
    m_currKeys[key] = glfwGetKey(m_window, key) == GLFW_PRESS;
}

bool Application::isKeyDown(int key) const {
  return key >= 0 && key < KEY_COUNT && m_currKeys[key];
}

bool Application::isKeyPressed(int key) const {
  return key >= 0 && key < KEY_COUNT && m_currKeys[key] && !m_prevKeys[key];
}

}
