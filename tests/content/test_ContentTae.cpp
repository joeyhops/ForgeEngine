#include "support/Baseline.h"
#include "support/ContentLint.h"
#include "support/TestPaths.h"

#include <forge/AssetManager.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <set>

using namespace forge;
using namespace forge::test;

TEST_CASE("Content: TAE sidecars are well-formed (against baseline)",
          "[content][tae]") {
  const auto sidecars = findAssetFiles("", ".tae.json", true);
  REQUIRE_FALSE(sidecars.empty());

  std::set<std::string> used;
  for (const auto& r : collectClipRefs())
    used.insert(AssetManager::taeSidecarPath(r.path, r.taeKey));
  AssetManager::clear();

  std::vector<std::string> problems;
  for (const auto& rel : sidecars) {
    const auto p = lintTae(rel);
    problems.insert(problems.end(), p.begin(), p.end());
    const auto owner = lintTaeOwner(rel, used);
    problems.insert(problems.end(), owner.begin(), owner.end());
  }

  // The engine only ever loads *.tae.json, anything else in a tae/ dir is invisible to it
  for (const auto& rel : findAssetFiles("", "", true)) {
    const std::filesystem::path p(rel);
    if (p.parent_path().filename() == "tae" && !p.filename().string().ends_with(".tae.json"))
      problems.push_back(rel + ":stray-file-in-tae-dir");
  }
  checkBaseline("tae.txt", problems);
}
