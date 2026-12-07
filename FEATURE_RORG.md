# feature/rorg: set bonuses with one item less (proof of concept)

Not in the original game. A new item stat, `item_setitems_reduction` (ItemStatCost.txt ID 359), lowers the number of
pieces a set bonus needs, like Diablo III's Ring of Royal Grandeur.

The game logic lives in D2MOO's D2Common, on its branch `feature/rorg`. That branch's `doc/SetItemsReduction.md`
describes the rules, the code and the `.txt` setup.

This repository changes only the tooltip, so that it shows the bonuses the character actually has:

* `mods.h`: `STAT_ITEM_SETITEMS_REDUCTION` (359). It is declared here, not in the generated `D2Constants.h`.
* `mods.cpp`: `MODS_GetEffectiveSetItemCount`, used by `MODS_AppendSetBonusText` for `add func` = 2 set items.
  It copies D2MOO's `ITEMS_GetEffectiveSetItemCount`: the client binds to D2Common by ordinal and cannot import a
  function the original DLL does not export. Keep the two copies in agreement.

Without an ItemStatCost.txt row 359 the tooltip counts as the original does.

Not compiled or run yet.
