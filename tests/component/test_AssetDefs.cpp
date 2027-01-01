#include "support/TestPaths.h"

#include <forge/AssetManager.h>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace forge;
using namespace forge::test;
using Catch::Matchers::WithinAbs;

namespace {
// These tests write into AssetManager's global tables. clear() is safe here
// because the test process never creates GL objects.
struct ClearAssetsOnExit {
  ~ClearAssetsOnExit() { AssetManager::clear(); }
};
}

TEST_CASE("AssetManager loads weapon definitions with attacks and mesh offset",
          "[component][assets][defs]") {
  ClearAssetsOnExit guard;
  AssetManager::loadWeaponDefs(dataFile("defs/weapons_ok"));

  const WeaponDef* w = AssetManager::getWeaponDef("test_blade");
  REQUIRE(w != nullptr);
  CHECK(w->boneAttach == "weapon_h_r");
  CHECK(w->movesetId == "test_moveset");
  CHECK_THAT(w->meshOffset[3].y, WithinAbs(0.1, 1e-6));

  REQUIRE(w->attacks.count("r1") == 1);
  CHECK(w->attacks.at("r1").damage == 120.0f);
  CHECK(w->attacks.at("r1").name == "r1");
  REQUIRE(w->attacks.count("r2") == 1);
  CHECK(w->attacks.at("r2").damage == 200.0f);
  CHECK(w->attacks.at("r2").poiseDamage == AttackData{}.poiseDamage);

  CHECK(AssetManager::getWeaponDef("nope") == nullptr);
}

TEST_CASE("Weapon manifest paths are relative to the manifest's folder",
          "[component][assets][defs]") {
  ClearAssetsOnExit guard;
  const std::string dir = dataFile("defs/weapons_ok");
  AssetManager::loadWeaponDefs(dir);

  const WeaponDef* w = AssetManager::getWeaponDef("test_blade");
  REQUIRE(w != nullptr);
  CHECK(w->manifestPath == dir + "/test_blade/test_blade.weapon.json");
  CHECK(w->meshPath == dir + "/test_blade/test_blade.glb");
  REQUIRE(w->material.has_value());
  CHECK(w->material->albedoPath == dir + "/test_blade/textures/a.png");
  CHECK(w->material->normalMapPath == dir + "/shared/n.png");
  CHECK(w->material->metallicMapPath.empty());
  CHECK(w->material->roughness == 0.25f);
}

TEST_CASE("AssetManager loads moveset definitions",
          "[component][assets][defs]") {
  ClearAssetsOnExit guard;
  AssetManager::loadMovesetDefs(dataFile("defs/movesets_ok"));
  const MovesetDef* m = AssetManager::getMovesetDef("test_moveset");
  REQUIRE(m != nullptr);
  CHECK(m->clips.size() == 2);
  CHECK(m->clips.at("r1").path == "anim/test/slash.glb");
  CHECK(m->clips.at("r1").tae == "slash.greatsword");
  CHECK(m->clips.at("idle").tae.empty());
}

TEST_CASE("A sidecar is named after its clip unless a variant is named",
          "[component][assets][tae]") {
  CHECK(AssetManager::taeSidecarPath("anim/test/slash.glb") == "anim/test/tae/slash.tae.json");
  CHECK(AssetManager::taeSidecarPath("anim/test/slash.glb", "slash.greatsword") ==
        "anim/test/tae/slash.greatsword.tae.json");
}

// The folder holds five manifests: no boneAttach, wrong type, version from the future,
// a good one, and a second one with the good one's id
TEST_CASE("AssetManager skips a bad weapon manifest and keeps the rest",
          "[component][assets][defs][bug:F4]") {
  ClearAssetsOnExit guard;
  CHECK_NOTHROW(AssetManager::loadWeaponDefs(dataFile("defs/weapons_bad")));
  CHECK(AssetManager::getAllWeaponDefs().size() == 1);
  const WeaponDef* fine = AssetManager::getWeaponDef("fine");
  REQUIRE(fine != nullptr);
  CHECK(fine->boneAttach == "weapon_r"); // the first file with an id wins
}
