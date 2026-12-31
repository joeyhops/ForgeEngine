#include <forge/EventBus.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace forge;

namespace {
struct PingEvent { int value; };
struct PongEvent { std::string text; };
}

TEST_CASE("EventBus delivers events to subscribers in subscription order",
          "[unit][events]") {
  std::vector<int> calls;
  EventBus::subscribe<PingEvent>([&](const PingEvent& e) { calls.push_back(e.value); });
  EventBus::subscribe<PingEvent>([&](const PingEvent& e) { calls.push_back(e.value * 10); });

  EventBus::publish(PingEvent{ 3 });
  CHECK(calls == std::vector<int>{ 3, 30 });
}

TEST_CASE("EventBus keeps event types separate",
          "[unit][events]") {
  int pings = 0, pongs = 0;
  EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++pings; });
  EventBus::subscribe<PongEvent>([&](const PongEvent&) { ++pongs; });

  EventBus::publish(PongEvent{ "hi" });
  CHECK(pings == 0);
  CHECK(pongs == 1);
}

TEST_CASE("EventBus publishing with no subscribers is a no-op",
          "[unit][events]") {
  EventBus::publish(PingEvent{ 1 });
  SUCCEED();
}

TEST_CASE("EventBus clear removes every subscription",
          "[unit][events]") {
  int calls = 0;
  EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++calls; });
  EventBus::clear();
  EventBus::publish(PingEvent{ 1 });
  CHECK(calls == 0);
}


TEST_CASE("EventBus unsubscribe removes one handler and ignores stale ids",
          "[unit][events][unsubscribe]") {
  int a = 0, b = 0;
  const SubscriptionId ida = EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++a; });
  EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++b; });
  EventBus::unsubscribe(ida);
  EventBus::unsubscribe(ida);
  EventBus::unsubscribe(0);
  EventBus::publish(PingEvent{ 1 });
  CHECK(a == 0);
  CHECK(b == 1);
}

TEST_CASE("EventBus tolerates subscribing during a publish",
          "[unit][events][unsubscribe]") {
  int late = 0;
  EventBus::subscribe<PingEvent>([&, big = std::string(200, 'x')](const PingEvent&) {
    for (int i = 0; i < 100; ++i) EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++late; });
    CHECK(big.size() == 200); // the running handler's captures must still be alive
  });
  EventBus::publish(PingEvent{ 1 });
  CHECK(late == 0);
  EventBus::publish(PingEvent{ 1 });
  CHECK(late == 100);
}

TEST_CASE("EventBus unsubscribing during a publish takes effect at once",
          "[unit][events][unsubscribe]") {
  int self = 0, victim = 0;
  SubscriptionId selfId = 0, victimId = 0;
  selfId = EventBus::subscribe<PingEvent>([&, big = std::string(200, 'x')](const PingEvent&) {
    ++self;
    EventBus::unsubscribe(selfId);
    EventBus::unsubscribe(victimId);
    CHECK(big.size() == 200);
  });
  victimId = EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++victim; });
  EventBus::publish(PingEvent{ 1 });
  EventBus::publish(PingEvent{ 1 });
  CHECK(self == 1);
  CHECK(victim == 0);
}

TEST_CASE("EventBus survives nested publish and clear from inside a handler",
          "[unit][events][unsubscribe]") {
  std::vector<int> seen;
  EventBus::subscribe<PingEvent>([&](const PingEvent& e) {
    seen.push_back(e.value);
    if (e.value > 0) EventBus::publish(PingEvent{ e.value - 1 });
    else EventBus::clear();
  });
  EventBus::subscribe<PingEvent>([&](const PingEvent& e) { seen.push_back(100 + e.value); });
  EventBus::publish(PingEvent{ 2 });
  CHECK(seen == std::vector<int>{ 2, 1, 0 });
  EventBus::publish(PingEvent{ 5 });
  CHECK(seen.size() == 3);
}

TEST_CASE("ScopedSubscription unsubscribes on destruction, move-assignment and reset",
          "[unit][events][unsubscribe]") {
  int calls = 0;
  const auto make = [&] { return EventBus::subscribeScoped<PingEvent>([&](const PingEvent&) { ++calls; }); };
  {
    ScopedSubscription a = make();
    ScopedSubscription b = std::move(a);
    CHECK_FALSE(static_cast<bool>(a));
    EventBus::publish(PingEvent{ 1 });
    CHECK(calls == 1);
    b = make();
    EventBus::publish(PingEvent{ 1 });
    CHECK(calls == 2);
  }
  EventBus::publish(PingEvent{ 1 });
  CHECK(calls == 2);

  ScopedSubscription stale = make();
  EventBus::clear();
  int other = 0;
  EventBus::subscribe<PingEvent>([&](const PingEvent&) { ++other; });
  stale.reset();
  EventBus::publish(PingEvent{ 1 });
  CHECK(other == 1);
}
