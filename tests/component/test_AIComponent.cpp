#include <forge/AIComponent.h>
#include <forge/CombatComponent.h>
#include <forge/PhysicsWorld.h>
#include <forge/Transform.h>
#include <forge/WeaponDef.h>

#include <catch2/catch_test_macros.hpp>

using namespace forge;

TEST_CASE("AIComponent attacks with the numbers of the equipped weapon",
          "[component][ai][bug:C4]") {
  WeaponDef weapon;
  weapon.id = "test_sword";
  weapon.attacks["r1"].name = "r1";
  weapon.attacks["r1"].damage = 60.0f;
  weapon.attacks["r2"].name = "r2";
  weapon.attacks["r2"].damage = 110.0f;

  Transform transform;
  CombatComponent combat("enemy", 400.0f, 100.0f, 60.0f);
  combat.setWeapon(&weapon);
  AIComponent ai("enemy", transform, combat);

  float expected = 60.0f;
  SECTION("script picks r2") {
    ai.onChooseAttack = [] { return std::string("r2"); };
    expected = 110.0f;
  }
  SECTION("no script falls back to r1") {}

  const glm::vec3 player(0.0f, 0.0f, 1.0f);
  for (int i = 0; i < 5 && !combat.isAttacking(); ++i) ai.update(1.0f / 60.0f, player);
  REQUIRE(combat.isAttacking());
  CHECK(combat.getCurrentAttack().damage == expected);
}
