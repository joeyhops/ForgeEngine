#include <forge/SystemScheduler.h>
#include <forge/Logger.h>

#include <algorithm>
#include <chrono>

namespace forge {

void SystemScheduler::AddWorldSystem(IEntitySystem& system, int order) {
  if (m_dispatching) {
    LOG_ERROR("[Scheduler] '{}' added during a frame - ignored", system.Name());
    return;
  }  

  for (const auto& entry : m_worldSystems) {
    if (entry.order != order) continue;
    for (int s = 0; s < k_numStages; ++s) {
      const auto stage = static_cast<UpdateStage>(s);
      if (entry.system->WantsStage(stage) && system.WantsStage(stage)) {
        LOG_ERROR("[Scheduler] '{}' and '{}' share order {} in stage {} - give one a different order",
          entry.system->Name(), system.Name(), order, s);
        break;
      }
    }
  }

  auto pos = std::upper_bound(m_worldSystems.begin(), m_worldSystems.end(), order,
                              [](int value, const WorldEntry& entry){ return value < entry.order; });
  m_worldSystems.insert(pos, WorldEntry{ &system, order});
}

void SystemScheduler::RemoveWorldSystem(IEntitySystem& system) {
  if (m_dispatching) {
    LOG_ERROR("[Scheduler] '{}' removed during a frame - ignored", system.Name());
    return;
  }

  m_worldSystems.erase(
    std::remove_if(m_worldSystems.begin(), m_worldSystems.end(),
                   [&](const WorldEntry& entry) { return entry.system == &system; }),
    m_worldSystems.end()
  );
}

void SystemScheduler::RegisterEntity(Entity &entity) {
  m_pending.push_back({ &entity, true });
}

void SystemScheduler::UnregisterEntity(Entity &entity) {
  m_pending.push_back({ &entity, false });
}

void SystemScheduler::FlushLifecycle() {
  for (const auto& op : m_pending) {
    auto it = std::find(m_entities.begin(), m_entities.end(), op.entity);
    const bool known = (it != m_entities.end());
    if (op.add && !known) m_entities.push_back(op.entity);
    if (!op.add && known) m_entities.erase(it);
  }

  m_pending.clear();
}

void SystemScheduler::RunFrame(float dt) {
  m_dispatching = true;
  using Clock = std::chrono::steady_clock;
  auto stageStart = Clock::now();

  for (int s = 0; s < k_numStages; ++s) {
    dispatchStage(static_cast<UpdateStage>(s), dt);

    const auto now = Clock::now();
    const float ms = std::chrono::duration<float, std::milli>(now - stageStart).count();
    m_stageMs[s] += (ms - m_stageMs[s]) * 0.1f; // smoothed, so the number is readable
    stageStart = now;
  }
  m_dispatching = false;

  FlushLifecycle();
}

void SystemScheduler::dispatchStage(UpdateStage stage, float dt) {
  // m_gate is read per-call, not cached; GameFlowSystem changes it during frame-start
  for (Entity* entity : m_entities) {
    if (entity->IsActive())
      entity->UpdateSystems(stage, m_gate, dt);
  }
  for (const auto& entry : m_worldSystems) {
    if (entry.system->RunsDuring(m_gate) && entry.system->WantsStage(stage))
      entry.system->UpdateSystem(stage, dt);
  }
}

}
