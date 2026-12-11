#include "AppHdr.h"

#include "mpr.h"
#include "ng-init-branches.h"

#include "branch.h"
#include "frogcrawl.h"
#include "random.h"
#include "state.h"

void initialise_brentry()
{
    brentry = create_brentry();
}

FixedVector<level_id, NUM_BRANCHES> create_brentry()
{
    FixedVector<level_id, NUM_BRANCHES> candidate_brentry;

    for (branch_iterator it; it; ++it)
    {
        if (skip_branch_brentry(it))
            continue;

        const int depth = random_range(it->mindepth, it->maxdepth);

        candidate_brentry[it->id] = level_id(it->parent_branch, depth);

        // EVIL HACK: needed to prevent duplicate crypt entrance spawns
        if (crawl_state.game_is_descent() && it->id == BRANCH_CRYPT)
            candidate_brentry[it->id] = level_id(it->parent_branch, 5);
    }

    vector<branch_type> disabled_branch = random_choose_disabled_branches();

    for (branch_type disabled : disabled_branch)
    {
        dprf("Disabling branch: %s", branches[disabled].shortname);
        candidate_brentry[disabled].clear();
    }

    for (branch_iterator it; it; ++it)
    {
        int depth = it->numlevels;
        if (frog_coffee_break() && depth > 2)
        {
            switch (it->id)
            {
            case BRANCH_SWAMP:
            case BRANCH_SHOALS:
            case BRANCH_SNAKE:
            case BRANCH_SPIDER:
            case BRANCH_WITCH_WOOD:
            case BRANCH_SNOW_CASTLE:
            case BRANCH_LONELY_MOUNTAIN:
            case BRANCH_ANTI_MAGIC_CAVE:
            case BRANCH_DARK_CAVE:
            case BRANCH_DRAGONS_LAIR:
            case BRANCH_NUMENOR:
            case BRANCH_RLYEH:
            case BRANCH_OLYMPUS:
            case BRANCH_ASGARD:
            case BRANCH_PYRAMIDAL_MOUND:
            case BRANCH_MOUNT_MERU:
            case BRANCH_ELF:
            case BRANCH_CRYPT:
            case BRANCH_TOMB:
                depth = 2;
                break;
            case BRANCH_SLIME:
            case BRANCH_DEPTHS:
            case BRANCH_ZOT:
                depth = 3;
                break;
            default:
                break;
            }
        }
        brdepth[it->id] = depth;
    }

    return candidate_brentry;
}

bool skip_branch_brentry(branch_iterator branch_iter)
{
    return branch_is_unfinished(branch_iter->id)
            || branch_iter->parent_branch == NUM_BRANCHES;
}
