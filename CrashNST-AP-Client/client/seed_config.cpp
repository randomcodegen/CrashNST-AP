#include "seed_config.h"
#include "crate_catalogue.h"
#include "game_hooks.h"
#include "collectibles.h"
#include <algorithm>
#include <stdexcept>
std::int64_t access_item_id(const std::string &level)
{
    if (level.size() != 4 || (level[0] != 'L' && level[0] != 'B') || level[1] < '1' || level[1] > '3' ||
        !std::all_of(level.begin() + 2, level.end(), [](char digit) { return digit >= '0' && digit <= '9'; }))
        return 0;
    return 0xCB0000 + (level[0] == 'B' ? 1000 : 0) + (level[1] - '0') * 100 + (level[2] - '0') * 10 + level[3] - '0';
}

static std::set<std::string> parse_selected_levels(const Json::Value &root)
{
    std::set<std::string> parsed;
    if (!root.isArray() || root.empty() || root.size() > 102 || Json::FastWriter().write(root).size() > 4096)
        throw std::runtime_error("invalid selected_levels slot data");
    for (const auto &value : root)
        if (!value.isString() || !access_item_id(value.asString()) || !parsed.insert(value.asString()).second)
            throw std::runtime_error("invalid selected_levels slot data entry");
    return parsed;
}

static std::map<std::string, std::string> parse_placements(int mode, const Json::Value &placements,
                                                           const std::set<std::string> &selected,
                                                           const Json::Value &hub_campaigns)
{
    if (mode < 0 || mode > 2)
        throw std::runtime_error("Invalid level_shuffle slot data");
    if (!placements.isObject() || placements.size() != selected.size() ||
        Json::FastWriter().write(placements).size() > 8192)
        throw std::runtime_error("Invalid level_placements slot data");
    std::set<char> campaigns;
    if (!hub_campaigns.isArray() || hub_campaigns.empty() || hub_campaigns.size() > 3)
        throw std::runtime_error("Invalid selected_campaigns slot data");
    for (const auto &game : hub_campaigns)
        if (!game.isUInt() || game.asUInt() < 1 || game.asUInt() > 3 || !campaigns.insert('0' + game.asUInt()).second)
            throw std::runtime_error("Invalid selected_campaigns slot data");
    for (const auto &[destination, source] : secret_stages)
        if (selected.count(destination) && (!selected.count(source) || placements[destination] != destination))
            throw std::runtime_error("Invalid secret-stage placement");
    for (const auto &[destination, source] : c2_secret_entrances)
        if (selected.count(destination) && !selected.count(source))
            throw std::runtime_error("Missing secret-entrance source level");
    std::map<std::string, std::string> result;
    std::set<std::string> destinations;
    for (const auto &source : placements.getMemberNames())
    {
        const auto &destination = placements[source];
        const bool secret = std::any_of(secret_stages.begin(), secret_stages.end(),
                                        [&](const auto &entry) { return source == entry.first; });
        if (!access_item_id(source) || (!selected.count(source) && !ingame::collectible_spec(source.c_str())) ||
            (mode != 2 && !selected.count(source)) || (!secret && !campaigns.count(source[1])) ||
            (secret && destination != source) || !destination.isString() || !selected.count(destination.asString()) ||
            !destinations.insert(destination.asString()).second ||
            ((source[0] == 'B' || source == "L127" || destination == "L127" || !mode) &&
             destination.asString() != source) ||
            (source[0] == 'L' && destination.asString()[0] != 'L') ||
            (mode == 1 && source[1] != destination.asString()[1]))
            throw std::runtime_error("Invalid level destination permutation");
        result.emplace(source, destination.asString());
    }
    return result;
}

bool has_access(const std::vector<std::pair<std::int64_t, int>> &received, const std::string &level)
{
    const auto id = access_item_id(level);
    return id && std::any_of(received.begin(), received.end(), [id](const auto &item) { return item.first == id; });
}

bool level_locked(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                  const std::string &level, const std::set<std::int64_t> &cleared)
{
    auto source = level.substr(0, 4);
    const auto character_locked = [&](const std::string &key) {
        return seed.shuffle_characters && !has_character(required_character(key), seed.starting_character, received);
    };
    if (level == "L307-alternate" || level == "L319-alternate")
        return !seed.levels.count(source) || character_locked(source) ||
               (seed.level_access_locks && !has_access(received, source)) ||
               (!seed.rules.gate_relics.empty() &&
                !collectible_gate_met(seed.rules, level, "clear", ingame::owned_items(received)));
    if (source.size() == 4 && source[0] == 'S')
    {
        source[0] = 'L';
        const auto route = std::find_if(c2_secret_entrances.begin(), c2_secret_entrances.end(),
                                        [&](const auto &entry) { return source == entry.first; });
        if (route == c2_secret_entrances.end() || !seed.levels.count(source) || !seed.levels.count(route->second) ||
            character_locked(source) || (seed.level_access_locks && !has_access(received, source)))
            return true;
        if (level_accessible(seed, received, route->second, cleared))
            return false;
        return level_locked(seed, received, "S" + std::string(route->second).substr(1), cleared);
    }
    const auto placement = seed.placements.find(source);
    if (placement == seed.placements.end())
        return true;
    const auto &destination = placement->second;
    auto physical = source;
    for (const auto &[secret, parent] : secret_stages)
        if (source == secret)
        {
            if (character_locked(parent))
                return true;
            for (const auto &[entrance, target] : seed.placements)
                if (target == parent)
                    physical = entrance;
        }
    const auto bosses = seed.rules.boss_requirements.find(destination);
    const bool has_collectible_gates =
        !seed.rules.gate_relics.empty() || !seed.rules.gate_crystals[1].empty() || !seed.rules.gate_crystals[2].empty();
    return character_locked(destination) ||
           (has_collectible_gates &&
            !collectible_gate_met(seed.rules, destination, "clear", ingame::owned_items(received))) ||
           (seed.rules.gated_finals.count(destination) && !cortex_requirements_met(seed.rules, received, cleared)) ||
           (bosses != seed.rules.boss_requirements.end() &&
            !std::all_of(bosses->second.begin(), bosses->second.end(),
                         [&](auto boss) { return cleared.count(boss); })) ||
           !seed.levels.count(destination) || (seed.level_access_locks && !has_access(received, destination)) ||
           !hub_area_unlocked(seed, received, physical[1] - '0', hub_area(physical));
}

bool hub_area_unlocked(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                       unsigned campaign, unsigned area)
{
    if (campaign < 1 || campaign > 3 || area < 1 || area > (campaign == 1 ? 3u : 5u))
        return false;
    if (!seed.hub_area_locks || area == 1)
        return true;
    return std::count_if(received.begin(), received.end(), [id = hub_access_item(campaign, area)](const auto &item) {
               return item.first == id;
           }) >= (campaign == 3 ? 1 : area - 1);
}

bool level_accessible(const SeedConfig &seed, const std::vector<std::pair<std::int64_t, int>> &received,
                      const std::string &level, const std::set<std::int64_t> &cleared)
{
    const auto entrance = std::find_if(seed.placements.begin(), seed.placements.end(),
                                       [&](const auto &entry) { return entry.second == level; });
    return entrance != seed.placements.end() && !level_locked(seed, received, entrance->first, cleared);
}

static CampaignGoals parse_goals(const Json::Value &levels, const std::set<std::string> &selected,
                                 const std::map<CheckKey, std::int64_t> &checks, const Json::Value &goal)
{
    if (goal["type"] == "cortex_requirements")
    {
        if (!goal.isObject() || goal.size() != 4 || !goal["boss_mode"].isString() ||
            (goal["boss_mode"] != "cortex" && goal["boss_mode"] != "all_bosses" &&
             goal["boss_mode"] != "cortex_last") ||
            !goal["requirements"].isObject() || goal["requirements"].empty() || goal["requirements"].size() > 2)
            throw std::runtime_error("Invalid Cortex requirements");
        Json::Value base_goal(Json::objectValue);
        base_goal["type"] = goal["boss_mode"];
        base_goal["required"] = goal["required"];
        auto result = parse_goals(levels, selected, checks, base_goal);
        result.type = "cortex_requirements";
        for (const auto &kind : goal["requirements"].getMemberNames())
        {
            const auto &count = goal["requirements"][kind];
            if ((kind != "level_clears" && kind != "token_hunt") || !count.isUInt() || !count.asUInt() ||
                count.asUInt() > (kind == "level_clears" ? result.regular_levels.size() : checks.size()))
                throw std::runtime_error("Invalid Cortex requirement target");
            result.requirements[kind] = count.asUInt();
        }
        return result;
    }
    if (!levels.isArray() || levels.size() > 16 || Json::FastWriter().write(levels).size() > 1024)
        throw std::runtime_error("Invalid or missing goal_levels slot data");
    CampaignGoals result;
    const bool future_tense = goal.isObject() && goal.isMember("future_tense");
    if (!goal.isObject() || goal.size() != (future_tense ? 3 : 2) || !goal["type"].isString() || !goal["required"].isUInt() ||
        Json::FastWriter().write(goal).size() > 1024)
        throw std::runtime_error("Invalid victory_goal slot data");
    result.type = goal["type"].asString();
    result.required = goal["required"].asUInt();
    for (unsigned game = 1; game <= 3; ++game)
        if (result.type == "secret_ending_" + std::to_string(game))
            result.ending_campaign = game;
    if (future_tense && (result.ending_campaign != 3 || goal["future_tense"] != true || !selected.count("L333")))
        throw std::runtime_error("Invalid Future Tense secret ending settings");
    if (result.type != "cortex" && result.type != "all_bosses" && result.type != "cortex_last" &&
        result.type != "level_clears" && result.type != "token_hunt" && !result.ending_campaign)
        throw std::runtime_error("Unknown victory goal type");
    for (const auto &value : levels)
    {
        if (!value.isString())
            throw std::runtime_error("Invalid goal level");
        const auto level = value.asString();
        const bool boss = level.size() == 4 && level[0] == 'B' && level[1] >= '1' && level[1] <= '3' &&
                          level[2] == '0' && level[3] >= '1' && level[3] <= (level[1] == '1' ? '6' : '5');
        const bool hall = result.ending_campaign == 1 && level == "L127";
        if ((!boss && !hall) ||
            (!hall && result.type != "all_bosses" && result.type != "cortex_last" && level != "B106" &&
             level != "B205" && level != "B305") ||
            !selected.count(level) || !result.levels.insert(level).second)
            throw std::runtime_error("Goal bosses must be unique selected bosses matching the goal type");
    }
    for (const auto &level : selected)
    {
        if (!access_item_id(level))
            throw std::runtime_error("Invalid selected goal level");
        if (level[0] == 'L')
            result.regular_levels.insert(level);
        const auto check = checks.find({level, "clear"});
        if (check == checks.end() || check->second <= 0)
            throw std::runtime_error("Goal requires a clear check for every selected level");
    }
    if (result.type == "all_bosses" || result.type == "cortex_last")
        for (const auto &level : result.levels)
            for (char number = '1'; number <= (level[1] == '1' ? '6' : '5'); ++number)
                if (!result.levels.count(std::string("B") + level[1] + '0' + number))
                    throw std::runtime_error("All-bosses goal requires every boss in its goal campaigns");
    if (result.ending_campaign)
    {
        const auto game = result.ending_campaign;
        const auto expected = game == 1 ? "L127" : game == 2 ? "B205" : "B305";
        if (result.levels != std::set<std::string>{expected} || result.required != (game == 1 ? 20u : 0u))
            throw std::runtime_error("Invalid secret ending objective");
        if (game > 1)
            for (const auto &level : ingame::collectible_specs)
                if (level.key[1] == '0' + game && std::strcmp(level.key, "L333") != 0 && !selected.count(level.key))
                    throw std::runtime_error("Secret ending requires the complete original campaign");
        using ingame::RewardKind;
        const auto add_group = [&](RewardKind kind, unsigned target = 0) {
            auto rewards = ingame::reward_items(game, kind, selected, !future_tense);
            if (target > rewards.size())
                throw std::runtime_error("Too few collectibles for the secret ending");
            if (!target)
                target = static_cast<unsigned>(rewards.size());
            result.ending_rewards.push_back({std::move(rewards), target});
        };
        if (game == 3)
        {
            add_group(RewardKind::Gems, 44);
            add_group(RewardKind::Crystals, 25);
            add_group(RewardKind::Relics, 30);
        }
        else
        {
            add_group(RewardKind::Gems, game == 1 ? 20u : 0u);
            if (game == 2)
                add_group(RewardKind::Crystals);
        }
    }
    else if (result.type == "cortex" || result.type == "all_bosses" || result.type == "cortex_last")
    {
        if (result.levels.empty() || result.required)
            throw std::runtime_error("Boss goal requires bosses and no counter target");
    }
    else if (!result.levels.empty() || !result.required || result.required > checks.size() ||
             (result.type == "level_clears" && result.required > result.regular_levels.size()))
        throw std::runtime_error("Invalid victory counter target");
    return result;
}

static unsigned ending_reward_progress(const CampaignGoals &goals,
                                       const std::vector<std::pair<std::int64_t, int>> &received)
{
    const auto owned = ingame::owned_items(received);
    unsigned count = 0;
    for (const auto &group : goals.ending_rewards)
        count += std::min(group.target, ingame::owned_rewards(group.items, owned));
    return count;
}

unsigned goal_progress(const CampaignGoals &goals, const std::set<std::string> &completed,
                       const std::map<CheckKey, std::int64_t> &checks, const std::set<std::int64_t> &acknowledged,
                       const std::vector<std::pair<std::int64_t, int>> &received)
{
    if (goals.ending_campaign)
        return ending_reward_progress(goals, received);
    if (goals.type == "token_hunt")
        return static_cast<unsigned>(std::count_if(received.begin(), received.end(),
                                                   [](const auto &item) { return item.first == 0xcb0000 + 2203; }));
    const auto &levels = goals.type == "level_clears" ? goals.regular_levels : goals.levels;
    return static_cast<unsigned>(std::count_if(levels.begin(), levels.end(), [&](const auto &level) {
        const auto check = checks.find({level, "clear"});
        return completed.count(level) && check != checks.end() && acknowledged.count(check->second);
    }));
}
bool ending_items_ready(const CampaignGoals &goals, const std::vector<std::pair<std::int64_t, int>> &received)
{
    return ending_reward_progress(goals, received) == goals.ending_reward_target() &&
           std::count_if(received.begin(), received.end(), [&](const auto &item) {
               return item.first == goals.ending_hub_item;
           }) >= goals.ending_hub_count;
}

bool goals_complete(const CampaignGoals &goals, const std::set<std::string> &completed,
                    const std::map<CheckKey, std::int64_t> &checks, const std::set<std::int64_t> &acknowledged,
                    const std::vector<std::pair<std::int64_t, int>> &received, save_probe::C2SecretExits c2_exits,
                    bool ending_seen)
{
    if (goals.ending_campaign)
    {
        if (!ending_items_ready(goals, received))
            return false;
        if ((goals.requires_ending_scene() && !ending_seen) || (goals.requires_c2_secret_exits() && !c2_exits.all()))
            return false;
    }
    else if (goals.type == "cortex_requirements")
    {
        CheckRules rules;
        rules.cortex_requirements = goals.requirements;
        for (const auto &level : goals.regular_levels)
        {
            const auto found = checks.find({level, "clear"});
            if (found != checks.end())
                rules.regular_clears.insert(found->second);
        }
        if (!cortex_requirements_met(rules, received, acknowledged))
            return false;
    }
    else if (goals.type != "cortex" && goals.type != "all_bosses" && goals.type != "cortex_last")
        return goal_progress(goals, completed, checks, acknowledged, received) >= goals.required;
    if (goals.levels.empty())
        return false;
    return std::all_of(goals.levels.begin(), goals.levels.end(), [&](const auto &level) {
        const auto check = checks.find({level, "clear"});
        return completed.count(level) && check != checks.end() && acknowledged.count(check->second);
    });
}

static const std::map<std::string, CheckKey> &location_catalogue()
{
    static const auto catalogue = [] {
        const std::pair<std::int64_t, CheckKey> locations[]{
#include "location_specs.inc"
        };
        std::map<std::string, CheckKey> result;
        for (const auto &[id, check] : locations)
            result.emplace(std::to_string(id), check);
        for (const auto &box : box_specs)
            result.emplace(std::to_string(box.id), CheckKey{box.level, box.event_name()});
        return result;
    }();
    return catalogue;
}

static Json::Value unpack_check_groups(const Json::Value &groups)
{
    const auto &catalogue = location_catalogue();
    if (!groups.isArray() || groups.size() > catalogue.size())
        throw std::runtime_error("Invalid NST check groups");
    Json::Value checks(Json::objectValue);
    for (const auto &group : groups)
    {
        if (!group.isArray() || group.size() != 2)
            throw std::runtime_error("Invalid NST check group");
        const auto &routes = group[0u], &ids = group[1u];
        if (!routes.isArray() || routes.empty() || routes.size() > 3 ||
            !ids.isArray() || ids.empty() || ids.size() > catalogue.size())
            throw std::runtime_error("Invalid NST check group");
        for (const auto &route : routes)
            if (!route.isArray() || route.size() > 40 ||
                std::any_of(route.begin(), route.end(), [](const auto &item) { return !item.isInt64(); }))
                throw std::runtime_error("Invalid NST check route");
        for (const auto &id : ids)
        {
            if (!id.isInt64())
                throw std::runtime_error("Invalid NST check ID");
            const auto key = std::to_string(id.asInt64());
            if (!catalogue.count(key) || checks.isMember(key))
                throw std::runtime_error("Unknown or duplicate NST check ID");
            checks[key] = routes;
        }
    }
    return checks;
}

static Json::Value alternate_routes(const Json::Value &routes)
{
    Json::Value result(Json::arrayValue);
    for (Json::ArrayIndex i = 1; i < routes.size(); ++i)
        result.append(routes[i]);
    return result;
}

Json::Value expand_compact_slot_data(const Json::Value &slot)
{
    if (slot["protocol"] != compact_seed_protocol)
        return {};
    const auto &placements = slot["level_placements"];
    if (!placements.isObject() || placements.empty() || placements.size() > 102)
        throw std::runtime_error("Invalid NST compact level placements");
    Json::Value levels(Json::arrayValue);
    for (const auto &destination : placements)
        levels.append(destination);
    const auto selected = parse_selected_levels(levels);
    const auto checks = unpack_check_groups(slot["check_groups"]);
    const auto local_checks = unpack_check_groups(slot["local_reward_groups"]);
    const auto &vanilla = slot["vanilla_reward_ids"];
    if (!vanilla.isArray() || vanilla.size() > std::size(ingame::collectible_specs) * 4)
        throw std::runtime_error("Invalid NST vanilla reward IDs");
    std::set<std::int64_t> vanilla_ids;
    for (const auto &id : vanilla)
        if (!id.isInt64() || !vanilla_ids.insert(id.asInt64()).second)
            throw std::runtime_error("Invalid or duplicate NST vanilla reward ID");

    Json::Value result(Json::objectValue);
    for (const auto &key : slot.getMemberNames())
        if (key != "check_groups" && key != "local_reward_groups" && key != "vanilla_reward_ids")
            result[key] = slot[key];
    result["protocol"] = slot.isMember("starting_character") || slot.isMember("shuffle_characters")
                             ? character_seed_protocol : collectible_seed_protocol;
    result["selected_levels"] = std::move(levels);
    auto &primary = result["check_requirements"] = Json::Value(Json::objectValue);
    auto &alternates = result["alternate_check_requirements"] = Json::Value(Json::objectValue);
    auto &rewards = result["collectible_locations"] = Json::Value(Json::objectValue);
    auto &local = result["local_reward_sources"] = Json::Value(Json::objectValue);
    for (const auto &key : checks.getMemberNames())
    {
        const auto &routes = checks[key];
        primary[key] = routes[0u];
        if (routes.size() > 1)
            alternates[key] = alternate_routes(routes);
    }
    for (const auto &spec : ingame::collectible_specs)
        if (selected.count(spec.key))
            for (unsigned i = 0; i < std::size(spec.items); ++i)
            {
                if (!spec.items[i])
                    continue;
                const auto id = ingame::collectible_location(spec, i);
                const auto key = std::to_string(id);
                if (primary.isMember(key))
                {
                    rewards[key]["item"] = Json::Int64(spec.items[i]);
                    rewards[key]["mode"] = vanilla_ids.erase(id) ? "vanilla" : "randomized";
                    continue;
                }
                const auto &routes = local_checks[key];
                if (routes.isNull())
                    throw std::runtime_error("Missing NST local collectible rule");
                auto &reward = local[key];
                reward["level"] = spec.key;
                reward["event"] = ingame::collectible_events[i];
                reward["item"] = Json::Int64(spec.items[i]);
                reward["requirements"] = routes[0u];
                reward["alternate_requirements"] = alternate_routes(routes);
            }
    if (!vanilla_ids.empty() || local.size() != local_checks.size())
        throw std::runtime_error("Invalid NST compact collectible sources");
    return result;
}

Json::Value expand_checks(const Json::Value &slot)
{
    const auto &rules = slot["check_requirements"];
    const auto &catalogue = location_catalogue();
    if (!rules.isObject() || rules.empty() || rules.size() > catalogue.size())
        throw std::runtime_error("Invalid NST check IDs");
    const auto levels = parse_selected_levels(slot["selected_levels"]);
    Json::Value checks(Json::objectValue);
    for (const auto &id : rules.getMemberNames())
    {
        const auto found = catalogue.find(id);
        if (found == catalogue.end() || !levels.count(found->second.first))
            throw std::runtime_error("Unknown NST check ID or level outside the selected pool");
        checks[id]["level"] = found->second.first;
        checks[id]["event"] = found->second.second;
    }
    return checks;
}

static std::map<CheckKey, std::int64_t> parse_checks(const Json::Value &root)
{
    std::map<CheckKey, std::int64_t> parsed;
    if (!root.isObject() || Json::FastWriter().write(root).size() > 1024 * 1024)
        throw std::runtime_error("invalid checks slot data");
    if (root.empty())
        throw std::runtime_error("empty checks slot data");
    for (const auto &id_text : root.getMemberNames())
    {
        const auto &value = root[id_text];
        std::size_t end = 0;
        std::int64_t id = 0;
        try
        {
            id = std::stoll(id_text, &end);
        }
        catch (const std::exception &)
        {
            throw std::runtime_error("invalid checks slot data entry");
        }
        if (end != id_text.size() || id <= 0 || !value.isObject() || !value["level"].isString() ||
            !value["event"].isString() || value["level"].asString().size() != 4 ||
            !parsed.emplace(CheckKey{value["level"].asString(), value["event"].asString()}, id).second)
            throw std::runtime_error("invalid checks slot data entry");
        const auto event = value["event"].asString(), level = value["level"].asString();
        if (event.rfind("box:", 0) == 0)
        {
            const auto &catalogue = location_catalogue();
            const auto found = catalogue.find(id_text);
            if (found == catalogue.end() || found->second != CheckKey{level, event})
                throw std::runtime_error("Box check differs from pinned crate manifest");
        }
    }
    return parsed;
}

SeedConfig::SeedConfig(const Json::Value &slot)
{
    if (!supported_seed_protocol(slot["protocol"]))
        throw std::runtime_error("Unsupported seed protocol. Generate a seed with the current APWorld");
    const auto expanded_data = expand_compact_slot_data(slot);
    const auto &data = expanded_data.isNull() ? slot : expanded_data;
    if (!data["level_shuffle"].isInt())
        throw std::runtime_error("Invalid seed shuffle mode");
    if (!data["hub_area_locks"].isBool() || !data["level_access_locks"].isBool())
        throw std::runtime_error("Invalid seed lock settings");
    hub_area_locks = data["hub_area_locks"].asBool();
    level_access_locks = data["level_access_locks"].asBool();
    const auto expanded = expand_checks(data);
    checks = parse_checks(expanded);
    levels = parse_selected_levels(data["selected_levels"]);
    shuffle = data["level_shuffle"].asInt();
    placements = parse_placements(shuffle, data["level_placements"], levels, data["selected_campaigns"]);
    goals = parse_goals(data["goal_levels"], levels, checks, data["victory_goal"]);
    for (const auto *flag : {"boss_crystal_locks", "secret_relic_locks", "key_checks"})
        if (data.isMember(flag) &&
            (!data[flag].isBool() || (data[flag].asBool() && data["protocol"].asInt() < collectible_seed_protocol)))
            throw std::runtime_error("Invalid collectible option for seed protocol");
    if ((goals.ending_campaign && data["protocol"].asInt() < collectible_seed_protocol) ||
        levels.count("L127") != (goals.ending_campaign == 1))
        throw std::runtime_error("Invalid ending for seed protocol");
    if (goals.ending_campaign && data["selected_campaigns"].isArray() &&
        std::none_of(data["selected_campaigns"].begin(), data["selected_campaigns"].end(),
                     [&](const auto &game) { return game.asUInt() == goals.ending_campaign; }))
        throw std::runtime_error("Secret ending requires its campaign hub");
    if (data["secret_relic_locks"] == true)
        for (const auto &[portal, destination] : placements)
            if ((portal == "L326" || portal == "L328" || portal == "L330" || destination == "L326" ||
                 destination == "L328" || destination == "L330") &&
                portal != destination)
                throw std::runtime_error("Relic-locked entrances require their original stages");
    for (const auto *level : {"L115", "L124"})
        if (bool(checks.count({level, "key"})) != (data["key_checks"] == true && levels.count(level)))
            throw std::runtime_error("Invalid Crash 1 key checks");
    if (hub_area_locks && goals.ending_campaign)
    {
        const auto game = goals.ending_campaign;
        goals.ending_hub_item = hub_access_item(game, game == 1 ? 3 : 5);
        goals.ending_hub_count = game == 1 ? 2 : game == 2 ? 4 : 1;
    }
    rules = compile_check_rules(checks, data, levels, placements);
    const auto &character = data["starting_character"];
    const auto &shuffle_characters_value = data["shuffle_characters"];
    if (data["protocol"].asInt() == character_seed_protocol)
    {
        if (!character.isUInt() || character.asUInt() < 1 || character.asUInt() > 2 ||
            !shuffle_characters_value.isBool())
            throw std::runtime_error("Invalid starting character settings");
        starting_character = static_cast<Character>(character.asUInt());
        shuffle_characters = shuffle_characters_value.asBool();
    }
    else if (data.isMember("starting_character") || data.isMember("shuffle_characters"))
        throw std::runtime_error("Character settings require the current seed protocol");
    const auto &styles = data["movement_styles"];
    if (styles.isObject())
        for (const auto &level : styles.getMemberNames())
            if (levels.count(level) && styles[level].isUInt() && styles[level].asUInt() >= 1 &&
                styles[level].asUInt() <= 3)
                movement_styles[level] = styles[level].asUInt();
}
