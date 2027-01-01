#include "support/LogCapture.h"

#include <forge/SystemScheduler.h>

#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <string>
#include <utility>
#include <vector>

using namespace forge;
using forge::test::LogCapture;

namespace {

using Log = std::vector<std::string>;

// Appends its name to a shared log when it runs
class Probe : public IEntitySystem {
public:
  Probe(std::string name, UpdateStage stage, Log& log, std::function<void()> onRun = {})
    : m_name(std::move(name)), m_stage(stage), m_log(log), m_onRun(std::move(onRun)) {}

  const char* Name() const override { return m_name.c_str(); }
  bool WantsStage(UpdateStage s) const override { return s == m_stage; }
  void UpdateSystem(UpdateStage, float) override {
    m_log.push_back(m_name);
    if (m_onRun) m_onRun();
  }

private:
  std::string m_name;
  UpdateStage m_stage;
  Log& m_log;
  std::function<void()> m_onRun;
};

struct TestEntity : Entity {
  bool active = true;
  bool IsActive() const override { return active; }
};

constexpr float kDt = 1.0f / 60.0f;

}

TEST_CASE("Scheduler runs stages in frame order", "[unit][scheduler]") {
  Log log;
  Probe end("end", UpdateStage::FrameEnd, log);
  Probe post("post", UpdateStage::PostPhysics, log);
  Probe physics("physics", UpdateStage::Physics, log);
  Probe pre("pre", UpdateStage::PrePhysics, log);
  Probe start("start", UpdateStage::FrameStart, log);

  SystemScheduler scheduler;
  for (Probe* p : { &end, &post, &physics, &pre, &start })
    scheduler.AddWorldSystem(*p, 0);
  scheduler.RunFrame(kDt);

  CHECK(log == Log{ "start", "pre", "physics", "post", "end" });
  CHECK(LogCapture::count(spdlog::level::err) == 0); // same order, different stages: fine
}

TEST_CASE("Scheduler runs entities before world systems", "[unit][scheduler]") {
  Log log;
  Probe world("world", UpdateStage::PostPhysics, log);
  TestEntity a, b;
  a.AddSystem<Probe>("a1", UpdateStage::PostPhysics, log);
  a.AddSystem<Probe>("a2", UpdateStage::PostPhysics, log);
  b.AddSystem<Probe>("b1", UpdateStage::PostPhysics, log);

  SystemScheduler scheduler;
  scheduler.AddWorldSystem(world, 0);
  scheduler.RegisterEntity(a);
  scheduler.RegisterEntity(b);
  scheduler.FlushLifecycle();
  scheduler.RunFrame(kDt);

  CHECK(log == Log{ "a1", "a2", "b1", "world" });
}

TEST_CASE("Scheduler orders world systems by number, not registration", "[unit][scheduler]") {
  Log log;
  Probe late("late", UpdateStage::PostPhysics, log);
  Probe early("early", UpdateStage::PostPhysics, log);

  SystemScheduler scheduler;
  scheduler.AddWorldSystem(late, 300);
  scheduler.AddWorldSystem(early, 200);
  scheduler.RunFrame(kDt);

  CHECK(log == Log{ "early", "late" });
}

TEST_CASE("Scheduler reports two world systems sharing an order and a stage",
          "[unit][scheduler]") {
  Log log;
  Probe a("a", UpdateStage::PostPhysics, log);
  Probe b("b", UpdateStage::PostPhysics, log);

  SystemScheduler scheduler;
  scheduler.AddWorldSystem(a, 100);
  scheduler.AddWorldSystem(b, 100);

  CHECK(LogCapture::contains(spdlog::level::err, "share order 100"));
}

TEST_CASE("Systems are frozen by every gate unless they opt in", "[unit][scheduler]") {
  Log log;
  Probe normal("normal", UpdateStage::PostPhysics, log);
  Probe always("always", UpdateStage::PostPhysics, log);
  always.SetGates(k_gateAlways);

  SystemScheduler scheduler;
  scheduler.AddWorldSystem(normal, 0);
  scheduler.AddWorldSystem(always, 1);

  for (FrameGate gate : { FrameGate::HitStop, FrameGate::Sequence, FrameGate::SequenceHold }) {
    log.clear();
    scheduler.SetGate(gate);
    scheduler.RunFrame(kDt);
    CHECK(log == Log{ "always" });
  }
}

TEST_CASE("A gate set in FrameStart applies to the rest of the same frame",
          "[unit][scheduler]") {
  Log log;
  SystemScheduler scheduler;
  Probe flow("flow", UpdateStage::FrameStart, log,
             [&] { scheduler.SetGate(FrameGate::HitStop); });
  Probe sameStage("sameStage", UpdateStage::FrameStart, log);
  Probe physics("physics", UpdateStage::Physics, log);
  scheduler.AddWorldSystem(flow, 0);
  scheduler.AddWorldSystem(sameStage, 1);
  scheduler.AddWorldSystem(physics, 0);

  scheduler.RunFrame(kDt);
  CHECK(log == Log{ "flow" });
}

TEST_CASE("An entity unregistered mid-frame finishes that frame", "[unit][scheduler]") {
  Log log;
  SystemScheduler scheduler;
  TestEntity a, b;
  a.AddSystem<Probe>("a", UpdateStage::PrePhysics, log, [&] { scheduler.UnregisterEntity(b); });
  b.AddSystem<Probe>("b", UpdateStage::PrePhysics, log);
  scheduler.RegisterEntity(a);
  scheduler.RegisterEntity(b);
  scheduler.FlushLifecycle();

  scheduler.RunFrame(kDt);
  CHECK(log == Log{ "a", "b" });

  log.clear();
  scheduler.RunFrame(kDt);
  CHECK(log == Log{ "a" });
}

TEST_CASE("Inactive entities are skipped", "[unit][scheduler]") {
  Log log;
  TestEntity e;
  e.AddSystem<Probe>("e", UpdateStage::PrePhysics, log);
  SystemScheduler scheduler;
  scheduler.RegisterEntity(e);
  scheduler.FlushLifecycle();

  e.active = false;
  scheduler.RunFrame(kDt);
  CHECK(log.empty());

  e.active = true;
  scheduler.RunFrame(kDt);
  CHECK(log == Log{ "e" });
}
