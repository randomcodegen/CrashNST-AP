#pragma once
#include "ingame_protocol.h"
#include <set>
namespace ingame
{
    struct LevelClearObservations
    {
        std::uint64_t revision = 0;
        std::set<std::string> levels;
    };
    LevelClearObservations level_clear_observations(const std::string &profile, bool ready);
    std::uint64_t level_clear_revision();
    void update_collectibles(Shared &state, const std::string &zone);
    void restore_collectible_hooks();
    // AP owns clears and crystals apart from the save row, so time trial clocks always spawn
    // returns a clock graph test node's passed output, or 0 for any other node
    std::uintptr_t clock_test_output(std::uintptr_t outputs);
} // namespace ingame
