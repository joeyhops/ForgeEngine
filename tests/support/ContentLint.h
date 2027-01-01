#pragma once

#include <filesystem>
#include <set>
#include <string>
#include <vector>

namespace forge::test {

// Problem keys are "<asset path>:<location>:<code>". They're compared against
// committed baselines, so they must stay deterministic (sorted inputs,
// index-based locations, no absolute paths)

std::vector<std::string> findAssetFiles(const std::string& subdir, const std::string& suffix,
                                        bool recursive);

std::string assetRelative(const std::filesystem::path& abs);

bool assetExists(const std::string& rel);

std::vector<std::string> lintGraph(const std::string& rel);
std::vector<std::string> lintTae(const std::string& rel);
std::vector<std::string> lintDefs();

// Every clip a graph or moveset loads, with the sidecar key it loads it with
struct ClipRef { std::string path, clipName, taeKey; };
std::vector<ClipRef> collectClipRefs();

// Is the sidecar beside its clip, named after it, and pointing at it?
std::vector<std::string> lintTaeOwner(const std::string& rel, const std::set<std::string>& usedSidecars);

}
