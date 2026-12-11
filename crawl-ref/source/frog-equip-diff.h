/**
 * @file
 * @brief Live zero-side-effect equipment comparison diff (`equip_sim_diff`)
 *        for FrogCrawl v0.3 using DCSS 0.35.0's value-copyable
 *        `player_equip_set` and `unwind_var` RAII snapshots.
 **/

#pragma once

#include <string>

#include "item-def.h"

using std::string;

string frog_describe_equip_diff(const item_def &item);
