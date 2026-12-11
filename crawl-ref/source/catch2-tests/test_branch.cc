#include "catch_amalgamated.hpp"

#include "AppHdr.h"
#include "branch.h"

TEST_CASE( "is_random_subbranch_test", "[single-file]" ) {

    for (branch_iterator it; it; ++it)
    {
        branch_type branch = it->id;

        CAPTURE(branch);

        bool old_is_random_subbranch =
            (parent_branch(branch) == BRANCH_LAIR && branch != BRANCH_SLIME)
            || branch == BRANCH_ICKY_CAVE
            || branch == BRANCH_TIDAL_CAVE
            || branch == BRANCH_CAMELOT
            || branch == BRANCH_TROLL_CAVE;

        REQUIRE(old_is_random_subbranch == is_random_subbranch(branch));
    }
}
