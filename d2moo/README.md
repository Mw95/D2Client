# D2MOO branches of the dynamic-environment work

This session could not push to D2MOO, so its D2MOO commits are kept here as git bundles, one per plan. Each bundle holds the
branch `levels/plan-x` on top of upstream D2MOO commit `4c74633` ("Merge pull request #460"), which your clone needs to have.

To put a branch into your fork:

    cd <your D2MOO clone>
    git fetch <path to D2Client>/d2moo/levels-plan-2.bundle levels/plan-2:levels/plan-2
    git push -u origin levels/plan-2

A newer bundle replaces the older one with the same name. Each one contains the whole branch.
