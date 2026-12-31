-- combat_rules.lua
-- Decides what a landed hit means. Called by CombatSystem once per connecting swing.
--
-- ctx: damage, poiseDamage, damageType, defenderState, inReceptiveWindow,
--      receptiveType ("None" | "Parry" | "Deflect"), facingAngle,
--      defenderFacingAngle (0 = the defender looks straight at the attacker), perilous
--
-- Return { type, damage }:
--   "hit"             clean hit, ignores guard
--   "guard"           C++ lets 10% through and charges stamina, so return FULL damage
--   "parry_success"   no damage
--   "deflect_success" no damage

local DEFENCE_ARC = 100.0 -- degrees to either side that a guard or deflect covers

function onHitResolution(ctx)
  local facing = ctx.defenderFacingAngle <= DEFENCE_ARC

  if facing and ctx.inReceptiveWindow then
    if ctx.receptiveType == "Parry" then
      return { type = "parry_success", damage = 0.0 }
    elseif ctx.receptiveType == "Deflect" then
      return { type = "deflect_success", damage = 0.0 }
    end
  end

  -- Perilous attacks go through a guard. Dodge them, or time the deflect
  if facing and ctx.defenderState == "Guarding" and not ctx.perilous then
    return { type = "guard", damage = ctx.damage }
  end

  return { type = "hit", damage = ctx.damage }
end
