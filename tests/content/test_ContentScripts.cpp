#include "support/ContentLint.h"
#include "support/TestPaths.h"

#include <forge/AIComponent.h>
#include <forge/CombatComponent.h>
#include <forge/LuaState.h>
#include <forge/Transform.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

using namespace forge;
using namespace forge::test;

TEST_CASE("Content: every Lua script compiles",
          "[content][lua]") {
  const auto scripts = findAssetFiles("scripts", ".lua", true);
  REQUIRE_FALSE(scripts.empty());

  LuaState lua;
  for (const auto& rel : scripts) {
    // load_file compiles without running, so top-level references to engine
    // globals (FLAGS, Flags, playerCombat) can't produce false failures
    sol::load_result chunk = lua.get().load_file(assetFile(rel));
    INFO(rel);
    if (!chunk.valid()) {
      sol::error err = chunk;
      FAIL_CHECK(rel << ": " << err.what());
    }
  }
}

TEST_CASE("Content: combat_rules.lua returns resolutions the engine understands",
          "[content][lua][combat][contract]") {
  struct Ctx {
    const char* defenderState; bool receptive; const char* receptiveType; bool perilous;
    float defenderAngle; const char* expected;
  };
  const Ctx c = GENERATE(values<Ctx>({
    { "Idle",      false, "None",    false, 10.0f,  "hit" },
    { "Guarding",  false, "None",    false, 10.0f,  "guard" },
    { "Guarding",  false, "None",    false, 170.0f, "hit" },
    { "Guarding",  false, "None",    true,  10.0f,  "hit" },
    { "Attacking", true,  "Parry",   false, 10.0f,  "parry_success" },
    { "Idle",      true,  "Deflect", true,  10.0f,  "deflect_success" },
    { "Idle",      true,  "Deflect", false, 170.0f, "hit" },
  }));
  CAPTURE(c.defenderState, c.receptiveType, c.perilous, c.defenderAngle);

  LuaState lua;
  REQUIRE(lua.loadScript(assetFile("scripts/combat/combat_rules.lua")));
  sol::protected_function fn = lua.get()["onHitResolution"];
  REQUIRE(fn.valid());

  sol::table ctx = lua.get().create_table();
  ctx["damage"] = 120.0f;
  ctx["poiseDamage"] = 30.0f;
  ctx["damageType"] = "slash";
  ctx["defenderState"] = c.defenderState;
  ctx["inReceptiveWindow"] = c.receptive;
  ctx["receptiveType"] = c.receptiveType;
  ctx["facingAngle"] = 10.0f;
  ctx["defenderFacingAngle"] = c.defenderAngle;
  ctx["perilous"] = c.perilous;

  sol::protected_function_result r = fn(ctx);
  REQUIRE(r.valid());
  sol::table res = r;
  const std::string type = res.get_or("type", std::string("<missing>"));
  CHECK(type == c.expected);
  CHECK(res.get_or("damage", 0.0f) >= 0.0f);
}

TEST_CASE("Content: player_combat.lua uses a buffered press exactly once",
          "[content][lua][combat]") {
  LuaState lua;
  CombatComponent player("player", 500.0f, 100.0f, 80.0f);
  lua.get()["playerCombat"] = &player;
  lua.get().script("playerEquipment = { getEquipped = function() return '' end }");
  REQUIRE(lua.loadScript(assetFile("scripts/combat/player_combat.lua")));

  sol::table input = lua.get().create_table();
  input["attackLight"] = true;
  input["attackHeavy"] = false;
  input["guard"] = false;

  REQUIRE(lua.callFunction("onCombatUpdate", 0.016f, input));
  CHECK(player.isAttacking());
  CHECK_FALSE(input.get<bool>("attackLight"));

  // Already swinging: the press has to stay available for the buffer
  input["attackLight"] = true;
  REQUIRE(lua.callFunction("onCombatUpdate", 0.016f, input));
  CHECK(input.get<bool>("attackLight"));
}

TEST_CASE("Content: enemy_ai.lua only picks attacks that weapons define",
          "[content][lua][ai]") {
  LuaState lua;
  Transform transform;
  CombatComponent enemy("enemy", 400.0f, 100.0f, 60.0f);
  AIComponent ai("enemy", transform, enemy);
  lua.get()["enemyCombat"] = &enemy;
  lua.get()["enemyAI"] = &ai;
  REQUIRE(lua.loadScript(assetFile("scripts/ai/enemy_ai.lua")));
  REQUIRE(lua.callFunction("onAIInit"));
  const float calmSpeed = ai.getChaseSpeed();

  enemy.takeDamage(350.0f); // below 30%, so the first choice enrages
  sol::protected_function choose = lua.get()["onChooseAttack"];
  for (int i = 0; i < 50; ++i) {
    sol::protected_function_result r = choose();
    REQUIRE(r.valid());
    const std::string name = r.get<std::string>();
    CHECK((name == "r1" || name == "r2"));
  }
  CHECK(ai.getChaseSpeed() > calmSpeed);
  REQUIRE(lua.callFunction("onEnemyReset"));
  CHECK(ai.getChaseSpeed() == calmSpeed);
  REQUIRE(lua.callFunction("onAIUpdate", 5.0f));
}
