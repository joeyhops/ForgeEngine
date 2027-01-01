#pragma once
#include <string>
#include <unordered_map>

namespace forge {

struct MovesetClip {
  std::string path; // relative to asset root
  std::string tae; // sidecar name without ".tae.json", empty == +};
};

struct MovesetDef {
  std::string id;
  std::string manifestPath; // the .moveset.json this came from, relative to asset root
  std::unordered_map<std::string, MovesetClip> clips; // action key -> clip
};

}
