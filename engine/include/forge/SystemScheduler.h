#pragma once
#include <forge/EntitySystem.h>

#include <array>
#include <vector>

namespace forge {

// Orders shared by engine and game, the game slots its own systems around these.
// (see game/src/SystemOrder.h)
// Gaps of 100 leave room to insert.
constexpr int k_orderPhysics = 0;
constexpr int k_orderCombat = 300;

// Runs one simulation frame: every stage, in order, and within a stage, active entities first
// then world entities by ascending order
class SystemScheduler {
public:
  void AddWorldSystem(IEntitySystem& system, int order);
  void RemoveWorldSystem(IEntitySystem& system);

  void RegisterEntity(Entity& entity);
  void UnregisterEntity(Entity& entity);

  void RunFrame(float dt);

  void FlushLifecycle();

  void SetGate(FrameGate gate) { m_gate = gate; }
  FrameGate Gate() const { return m_gate; }

  // Smoothed CPu time per tick, millis
  float StageMs(UpdateStage stage) const { return m_stageMs[static_cast<int>(stage)]; }
private:
  struct WorldEntry { IEntitySystem* system; int order; };
  struct LifecycleOp { Entity* entity; bool add; };

  void dispatchStage(UpdateStage stage, float dt);

  std::vector<WorldEntry> m_worldSystems;
  std::vector<Entity*> m_entities;
  std::vector<LifecycleOp> m_pending;
  FrameGate m_gate = FrameGate::Run;
  bool m_dispatching = false;
  std::array<float, k_numStages> m_stageMs{};
};

}
