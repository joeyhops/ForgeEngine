#pragma once
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace forge {

enum class UpdateStage : uint8_t {
  FrameStart = 0,
  PrePhysics = 1,
  Physics = 2,
  PostPhysics = 3,
  FrameEnd = 4,
  NumStages = 5
};
constexpr int k_numStages = static_cast<int>(UpdateStage::NumStages);

enum class FrameGate : uint8_t {
  Run = 0, // normal play
  HitStop = 1, // brief freeze on impact
  Sequence = 2, // scripted moment: chosen actors keep animating
  SequenceHold = 3 // scripted moment: nothing moves
};

using GateMask = uint8_t;

constexpr GateMask GateBit(FrameGate g) {
  return static_cast<GateMask>(1u << static_cast<uint8_t>(g));
}
constexpr GateMask k_gateRunOnly = GateBit(FrameGate::Run);
constexpr GateMask k_gateAlways = 0x0F;

// Behavior with a declareed time to run
//
// Systems do not own the components they take them by reference in their constructor
// so whoever owns them must outlive the system
class IEntitySystem {
public:
  virtual ~IEntitySystem() = default;

  virtual const char* Name() const = 0; // for logs
  virtual bool WantsStage(UpdateStage stage) const = 0;
  virtual void UpdateSystem(UpdateStage stage, float dt) = 0;

  void SetGates(GateMask mask) { m_gates = mask; } 
  bool RunsDuring(FrameGate gate) const { return (m_gates & GateBit(gate)) != 0; }

private:
  GateMask m_gates = k_gateRunOnly;  
};

// Base for anything that owns per-entity systems
// Systems run in order they were added
class Entity {
public:
  Entity() = default;
  virtual ~Entity() = default;

  Entity(const Entity&) = delete;
  Entity& operator=(const Entity&) = delete;

  virtual bool IsActive() const { return true; }

  template<typename TSystem, typename... Args>
  TSystem& AddSystem(Args&&... args) {
    auto system = std::make_unique<TSystem>(std::forward<Args>(args)...);
    TSystem& ref = *system;
    m_systems.push_back(std::move(system));
    return ref;
  }

  void UpdateSystems(UpdateStage stage, FrameGate gate, float dt) {
    for (auto& system : m_systems) {
      if (system->RunsDuring(gate) && system->WantsStage(stage))
        system->UpdateSystem(stage, dt);        
    }
  }

private:
  std::vector<std::unique_ptr<IEntitySystem>> m_systems;
};

}
