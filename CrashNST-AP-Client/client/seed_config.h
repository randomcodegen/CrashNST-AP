#pragma once
#include "check_progress.h"
#include "character_options.h"
#include "hub_access.h"
#include "save_format.h"
#include <json/json.h>

inline constexpr int seed_protocol = 5;
inline constexpr int collectible_seed_protocol = 6;
inline constexpr int character_seed_protocol = 7;
inline constexpr int compact_seed_protocol = 8;
inline bool supported_seed_protocol(const Json::Value &value)
{
    return value.isInt() && value.asInt() >= seed_protocol && value.asInt() <= compact_seed_protocol;
}
using CheckKey = std::pair<std::string, std::string>;
// Legacy slots already contain expanded rules. Return null for those slots.
Json::Value expand_compact_slot_data(const Json::Value &slot);
Json::Value expand_checks(const Json::Value &slot);
struct EndingRewardGroup
{
    std::set<std::int64_t> items;
    unsigned target;
};
struct CampaignGoals
{
    std::set<std::string> levels, regular_levels;
    std::string type = "cortex";
    unsigned required = 0;
    std::map<std::string, unsigned> requirements;
    unsigned ending_campaign = 0;
    std::vector<EndingRewardGroup> ending_rewards;
    std::int64_t ending_hub_item = 0;
    unsigned ending_hub_count = 0;
    bool requires_c2_secret_exits() const { return ending_campaign == 2; }
    bool requires_ending_scene() const { return ending_campaign != 0; }
    unsigned ending_reward_target() const
    {
        unsigned total = 0;
        for (const auto &group : ending_rewards)
            total += group.target;
        return total;
    }
};
struct SeedConfig
{
    explicit SeedConfig(const Json::Value &data);
    std::map<CheckKey, std::int64_t> checks;
    std::set<std::string> levels;
    std::map<std::string, std::string> placements;
    int shuffle = 0;
    bool hub_area_locks = false, level_access_locks = true;
    Character starting_character = Character::vanilla;
    bool shuffle_characters = false;
    CampaignGoals goals;
    CheckRules rules;
    std::map<std::string, unsigned> movement_styles;
};
std::int64_t access_item_id(const std::string &level);
bool has_access(const std::vector<std::pair<std::int64_t, int>> &received, const std::string &level);
bool level_locked(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                  const std::string &level, const std::set<std::int64_t> &cleared = {});
bool level_accessible(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                      const std::string &level, const std::set<std::int64_t> &cleared = {});
bool hub_area_unlocked(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                       unsigned campaign, unsigned area);
unsigned goal_progress(const CampaignGoals &goals, const std::set<std::string> &completed,
                       const std::map<CheckKey, std::int64_t> &checks, const std::set<std::int64_t> &acknowledged,
                       const std::vector<std::pair<std::int64_t, int>> &received);
bool ending_items_ready(const CampaignGoals &goals,
                        const std::vector<std::pair<std::int64_t, int>> &received);
bool goals_complete(const CampaignGoals &goals, const std::set<std::string> &completed,
                    const std::map<CheckKey, std::int64_t> &checks, const std::set<std::int64_t> &acknowledged,
                    const std::vector<std::pair<std::int64_t, int>> &received,
                    save_probe::C2SecretExits c2_exits = {}, bool ending_seen = false);
