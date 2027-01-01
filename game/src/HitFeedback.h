#pragma once
#include <forge/Events.h>

// Shared by hit-stop, camera shake and damage numbers, so that "heavy" means
// the same thing to all three
inline bool isHeavyHit(const forge::EntityHitEvent& e) { return e.damage >= 150.0f; }
