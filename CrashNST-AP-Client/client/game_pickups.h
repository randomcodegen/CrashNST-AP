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
} // namespace ingame
