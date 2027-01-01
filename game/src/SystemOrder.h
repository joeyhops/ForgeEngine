#pragma once
#include <forge/SystemScheduler.h>

// World system order. Lower runs first within a stage, and all entity systems
// have already run by then. Reordering this table changes gameplay.
namespace order {

// FrameStart
constexpr int LevelLoad     = -100; // before anyone looks at the level
constexpr int CameraShake   = 0;
constexpr int HitFlash      = 5;
constexpr int GameFlow      = 10; // sets the gate: everything after sees the new value
constexpr int DamageNumbers = 20;
constexpr int Input         = 30;
constexpr int Look          = 40; // needs this frame's mouse delta

// PostPhysics
constexpr int Triggers      = 100;
constexpr int CombatScript  = forge::k_orderCombat - 100; // input -> tryAttack, before the tick
// forge::k_orderCombat     = 300
constexpr int QuestScript   = forge::k_orderCombat + 100; // sees this frame's kills
constexpr int Interaction   = 500;
constexpr int HitboxTrails  = 600;

}
