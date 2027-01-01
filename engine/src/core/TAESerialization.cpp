#include <forge/TAESerialization.h>
#include <forge/HitboxTypes.h>
#include <forge/SyncTrack.h>
#include <forge/Logger.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>
#include <system_error>
#include <algorithm>

namespace forge {

// Internal Helpers
static AnimEventType parseEventType(const std::string& s) {
  if (s == "SpawnHitbox") return AnimEventType::SpawnHitbox;
  if (s == "IFrame") return AnimEventType::IFrame;
  if (s == "SoundOneShot") return AnimEventType::SoundOneShot;
  if (s == "SFXSpawn") return AnimEventType::SFXSpawn;
  if (s == "ComboWindow") return AnimEventType::ComboWindow;
  if (s == "ParryWindow") return AnimEventType::ParryWindow;
  if (s == "DeflectWindow") return AnimEventType::DeflectWindow;
  if (s == "PerilousMark") return AnimEventType::PerilousMark;
  if (s == "RootMotionBegin") return AnimEventType::RootMotionBegin;
  if (s == "RootMotionEnd") return AnimEventType::RootMotionEnd;
  if (s == "RootMotionScale") return AnimEventType::RootMotionScale;
  if (s == "SetKinematic") return AnimEventType::SetKinematic;
  if (s == "RestorePhysics") return AnimEventType::RestorePhysics;
  if (s == "LockInput") return AnimEventType::LockInput;
  if (s == "UnlockInput") return AnimEventType::UnlockInput;
  if (s == "HyperArmorBegin") return AnimEventType::HyperArmorBegin;
  if (s == "HyperArmorEnd") return AnimEventType::HyperArmorEnd;
  if (s == "ScriptedSequence") return AnimEventType::ScriptedSequence;
  if (s == "StartTrail") return AnimEventType::StartTrail;
  if (s == "StopTrail") return AnimEventType::StopTrail;
  if (s == "SpawnImpactVFX") return AnimEventType::SpawnImpactVFX;
  if (s == "RecoveryBegin") return AnimEventType::RecoveryBegin;
  LOG_WARN("[TAE] Unkown event type '{}' - defaulting to SpawnHitbox.", s);
  return AnimEventType::SpawnHitbox;
}

static std::string eventTypeToString(AnimEventType t) {
  switch (t) {
    case AnimEventType::SpawnHitbox: return "SpawnHitbox";
    case AnimEventType::IFrame: return "IFrame";
    case AnimEventType::SoundOneShot: return "SoundOneShot";
    case AnimEventType::SFXSpawn: return "SFXSpawn";
    case AnimEventType::ComboWindow: return "ComboWindow";
    case AnimEventType::ParryWindow: return "ParryWindow";
    case AnimEventType::DeflectWindow: return "DeflectWindow";
    case AnimEventType::PerilousMark: return "PerilousMark";
    case AnimEventType::RootMotionBegin: return "RootMotionBegin";
    case AnimEventType::RootMotionEnd: return "RootMotionEnd";
    case AnimEventType::RootMotionScale: return "RootMotionScale";
    case AnimEventType::SetKinematic: return "SetKinematic";
    case AnimEventType::RestorePhysics: return "RestorePhysics";
    case AnimEventType::LockInput: return "LockInput";
    case AnimEventType::UnlockInput: return "UnlockInput";
    case AnimEventType::HyperArmorBegin: return "HyperArmorBegin";
    case AnimEventType::HyperArmorEnd: return "HyperArmorEnd";
    case AnimEventType::ScriptedSequence: return "ScriptedSequence";
    case AnimEventType::StartTrail: return "StartTrail";
    case AnimEventType::StopTrail: return "StopTrail";
    case AnimEventType::SpawnImpactVFX: return "SpawnImpactVFX";
    case AnimEventType::RecoveryBegin: return "RecoveryBegin";
  }
  return "SpawnHitbox";
}

// Load (full)
std::vector<AnimEvent> TAESerialization::load(const std::string& absPath,
                                              std::string& outRootBone,
                                              bool& outExtractY,
                                              SyncTrack& outSyncTrack)
{
  std::vector<AnimEvent> result;

  std::ifstream f(absPath);
  if (!f.is_open()) {
    LOG_WARN("[TAE] Cannot open sidecar: '{}'", absPath);
    return result;
  }

  nlohmann::json j;
  try {
    f >> j;
  } catch (const nlohmann::json::exception& e) {
    LOG_ERROR("[TAE] JSON Parse error in '{}': {}", absPath, e.what());
    return result;
  }

  // Top-level root motion fields
  // No key means no root motion. Every sidecar the editor saves has the key
  outRootBone = j.value("rootBone", std::string{});
  outExtractY = j.value("extractRootY", false);

  if (!j.contains("events") || !j["events"].is_array()) {
    LOG_WARN("[TAE] Sidecar '{}' has no events array", absPath);
    return result;
  }

  for (const auto& ev : j["events"]) {
    AnimEvent e;
    e.startTime = ev.value("startTime", 0.0f);
    e.endTime = ev.value("endTime", 0.0f);
    e.payload = ev.value("payload", std::string{});
    e.type = parseEventType(ev.value("type", std::string{}));

    if (ev.contains("capsules") && ev["capsules"].is_array()) {
      for (const auto& seg : ev["capsules"]) {
        forge::CapsuleSegment cs;
        if (seg.contains("p0") && seg["p0"].size() == 3)
          cs.localP0 = { seg["p0"][0], seg["p0"][1], seg["p0"][2] };
        if (seg.contains("p1") && seg["p1"].size() == 3)
          cs.localP1 = { seg["p1"][0], seg["p1"][1], seg["p1"][2] };
        if (seg.contains("r"))
          cs.radius = seg["r"].get<float>();
        e.capsules.push_back(cs);
      }
    }
    result.push_back(e);
  }

  outSyncTrack.events.clear();
  if (j.contains("syncEvents") && j["syncEvents"].is_array()) {
    for (const auto& se : j["syncEvents"]) {
      SyncEvent s;
      s.percentage = se.value("percentage", 0.0f);
      s.name = se.value("name", std::string{});
      outSyncTrack.events.push_back(std::move(s));
    }
    std::sort(outSyncTrack.events.begin(), outSyncTrack.events.end(),
              [](const SyncEvent& a, const SyncEvent& b) { return a.percentage < b.percentage; });
    outSyncTrack.rehash();
    LOG_INFO("[TAE] Loaded {} sync events from '{}'", outSyncTrack.events.size(), absPath);
  }

  LOG_INFO("[TAE] Loaded {} events from '{}'", result.size(), absPath);
  return result;
}

std::vector<AnimEvent> TAESerialization::load(const std::string& absPath,
                                              std::string& outRootBone,
                                              bool& outExtractY) {
  SyncTrack ignored;
  return load(absPath, outRootBone, outExtractY, ignored);
}

// load (convenience)
std::vector<AnimEvent> TAESerialization::load(const std::string& absPath) {
  std::string rootBone;
  bool extractY = false;
  SyncTrack ignored;
  return load(absPath, rootBone, extractY, ignored);
}

bool TAESerialization::save(const std::string& absPath, const AnimationClip& clip) {
  nlohmann::json j;
  j["clip"] = clip.sourcePath.empty() ? clip.name : clip.sourcePath;
  j["rootBone"] = clip.rootBoneName;
  j["extractRootY"] = clip.extractRootY;

  nlohmann::json eventsArr = nlohmann::json::array();
  for (const auto& e : clip.events) {
    nlohmann::json ev;
    ev["type"] = eventTypeToString(e.type);
    ev["startTime"] = e.startTime;
    ev["endTime"] = e.endTime;
    if (!e.payload.empty())
      ev["payload"] = e.payload;
    if (e.type == AnimEventType::SpawnHitbox && !e.capsules.empty()) {
      auto arr = nlohmann::json::array();
      for (const auto& seg : e.capsules) {
        arr.push_back({
          {"p0", { seg.localP0.x, seg.localP0.y, seg.localP0.z }},
          {"p1", { seg.localP1.x, seg.localP1.y, seg.localP1.z }},
          {"r", seg.radius }
        });
      }
      ev["capsules"] = arr;
    }
    eventsArr.push_back(ev);
  }
  j["events"] = eventsArr;

  if (!clip.syncTrack.events.empty()) {
    nlohmann::json syncArr = nlohmann::json::array();
    for (const auto& s : clip.syncTrack.events)
      syncArr.push_back({ {"name", s.name}, {"percentage", s.percentage} });
    j["syncEvents"] = syncArr;
  }

  // Write a temp file next to the target, then rename it over the target. A crash or a
  // full disk in the middle leaves the old sidecar as it was
  const std::string tmpPath = absPath + ".tmp";
  {
    std::ofstream f(tmpPath, std::ios::trunc);
    if (f.is_open()) f << j.dump(2);
    f.close(); // flushes; a full disk only shows up here. Also sets failbit if open failed
    if (!f) {
      LOG_ERROR("[TAE] Could not write to sidecar: '{}'", absPath);
      std::error_code ignored;
      std::filesystem::remove(tmpPath, ignored);
      return false;
    }
  }

  std::error_code ec;
  std::filesystem::rename(tmpPath, absPath, ec);
  if (ec) {
    LOG_ERROR("[TAE] Could not write to sidecar: '{}' ({})", absPath, ec.message());
    std::error_code ignored;
    std::filesystem::remove(tmpPath, ignored);
    return false;
  }

  LOG_INFO("[TAE] Saved {} events to '{}'", clip.events.size(), absPath);
  return true;
}
}
