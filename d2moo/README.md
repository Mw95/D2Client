# D2MOO branches of the dynamic-environment work

This session could not push to D2MOO, so its D2MOO commits are kept here as git bundles, one per plan. Each bundle holds the
branch `levels/plan-x` on top of upstream D2MOO commit `4c74633` ("Merge pull request #460"), which your clone needs to have.

To put a branch into your fork:

    cd <your D2MOO clone>
    git fetch <path to D2Client>/d2moo/levels-plan-2.bundle levels/plan-2:levels/plan-2
    git push -u origin levels/plan-2

A newer bundle replaces the older one with the same name. Each one contains the whole branch.

| Bundle | Branch | Contents |
|---|---|---|
| `levels-plan-2.bundle` | `levels/plan-2` | EnvCycles.txt, EnvLevelLight.txt, Weather.txt gameplay columns, server weather (packets 0x2D/0x2E) |
| `levels-plan-3.bundle` | `levels/plan-3` | Plan 2 plus the NightScale column in EnvLevelLight.txt |
| `levels-plan-4.bundle` | `levels/plan-4` | Plan 3 plus dynamic level generation: LevelShuffle, MazeLayouts, LevelBiomes, LevelVariance, and `tools/dynlevels` |
| `levels-plan-5.bundle` | `levels/plan-5` | Plan 4 plus world changes during the game: WalkIn.txt, MapEdits.txt, `WorldDyn.cpp`, packet 0x2F |
