#include "check_progress.h"
#include "character_options.h"
#include "ingame_protocol.h"
#include "hub_access.h"
#include "game_hooks.h"
#include <algorithm>
#include <stdexcept>

namespace
{
    struct LogicLevel
    {
        const char *key;
        const char *title;
        std::map<std::string, std::vector<std::int64_t>> rules;
        std::set<std::int64_t> secret_checks{};
    };
    const LogicLevel catalogue[]{
#include "check_logic_specs.inc"
    };
    const LogicLevel *level_logic(const std::string &key)
    {
        const auto found = std::find_if(std::begin(catalogue), std::end(catalogue),
                                        [&](const auto &entry) { return key == entry.key; });
        return found == std::end(catalogue) ? nullptr : found;
    }
    std::set<std::int64_t> known_items()
    {
        std::set<std::int64_t> result;
        for (const auto &level : catalogue)
            for (const auto &[event, ids] : level.rules)
                result.insert(ids.begin(), ids.end());
        for (unsigned game = 1; game <= 3; ++game)
            for (unsigned area = 2; area <= (game == 1 ? 3u : 5u); ++area)
                result.insert(hub_access_item(game, area));
        result.insert(std::begin(character_items) + 1, std::end(character_items));
        return result;
    }
    std::map<std::int64_t, unsigned> item_counts(const Json::Value &rule, const std::set<std::int64_t> &valid)
    {
        if (!rule.isArray() || rule.size() > 40)
            throw std::runtime_error("Invalid alternate route requirements");
        std::map<std::int64_t, unsigned> result;
        for (const auto &item : rule)
            if (!item.isInt64() || !valid.count(item.asInt64()) || ++result[item.asInt64()] > hub_item_limit(item.asInt64()))
                throw std::runtime_error("Unknown alternate route requirement");
        return result;
    }
} // namespace

unsigned box_marker_color(bool spoilers, const Json::Value &location_flags, std::int64_t location)
{
    if (!spoilers || !location_flags.isObject())
        return 0;
    const auto &flags = location_flags[std::to_string(location)];
    if (!flags.isUInt() || flags.asUInt() > 7)
        return 0;
    return ingame::item_color((flags.asUInt() & 4) ? 1u : flags.asUInt());
}
void CheckCounts::add(bool completed, bool reachable, bool known)
{
    done += completed;
    possible += completed || reachable;
    ++total;
    logic_known = logic_known && known;
}
std::string CheckCounts::text() const
{
    return std::to_string(done) + "/" + (logic_known ? std::to_string(possible) : "?") + " (" + std::to_string(total) +
           ")";
}
std::string LevelProgress::summary_text() const
{
    auto result = text();
    if (boxes.total)
        result += "   B: " + boxes.text();
    if (clears.total)
        result += "   E: " + clears.text();
    return result;
}
std::string CheckCounts::compact_text() const
{
    auto result = std::to_string(done) + "/" + (logic_known ? std::to_string(possible) : "?");
    if (!logic_known || possible != total)
        result += " (" + std::to_string(total) + ")";
    return result;
}
std::array<std::string, 3> LevelProgress::compact_lines() const
{
    std::array<std::string, 3> result{compact_text(), "", ""};
    const auto add = [&](unsigned line, const char *name, const CheckCounts &counts) {
        if (!counts.total)
            return;
        if (!result[line].empty())
            result[line] += ' ';
        result[line] += std::string(name) + ':' + counts.compact_text();
    };
    add(0, "E", clears);
    add(1, "B", boxes);
    add(1, "C", collectibles[1]);
    add(2, "G", collectibles[0]);
    add(2, "R", collectibles[2]);
    return result;
}
std::string LevelProgress::collectible_text() const
{
    std::string result;
    const char *labels[]{"G", "C", "R"};
    for (unsigned i : {1u, 0u, 2u})
        if (collectibles[i].total)
        {
            if (!result.empty())
                result += "   ";
            result += std::string(labels[i]) + ": " + collectibles[i].text();
        }
    return result;
}
std::array<CheckCounts, 3> campaign_progress(const CheckProgress &progress)
{
    std::array<CheckCounts, 3> result{};
    for (unsigned i = 0; i < result.size(); ++i)
        for (const auto &area : progress.areas[i])
        {
            result[i].done += area.done;
            result[i].possible += area.possible;
            result[i].total += area.total;
            result[i].logic_known = result[i].logic_known && area.logic_known;
        }
    return result;
}

CheckRules compile_check_rules(const std::map<std::pair<std::string, std::string>, std::int64_t> &checks,
                               const Json::Value &slot_data, const std::set<std::string> &selected,
                               const std::map<std::string, std::string> &placements)
{
    std::map<std::string, std::string> entrances;
    for (const auto &[source, destination] : placements)
        entrances[destination] = source;
    const auto &hubs = slot_data["selected_campaigns"];
    const auto has_hub = [&](unsigned campaign) {
        return std::any_of(hubs.begin(), hubs.end(),
                                             [&](const auto &hub) { return hub == campaign; });
    };
    CheckRules result;
    if (slot_data["boss_crystal_locks"] == true)
        for (unsigned game : {2u, 3u})
            result.gate_crystals[game - 1] = ingame::reward_items(game, ingame::RewardKind::Crystals, selected);
    if (slot_data["secret_relic_locks"] == true)
        result.gate_relics = ingame::reward_items(3, ingame::RewardKind::Relics, selected);
    const auto &victory = slot_data["victory_goal"];
    if (victory["type"] == "cortex_requirements")
    {
        for (const auto &kind : victory["requirements"].getMemberNames())
            result.cortex_requirements[kind] = victory["requirements"][kind].asUInt();
        for (const auto &goal : slot_data["goal_levels"])
            if (goal == "B106" || goal == "B205" || goal == "B305")
                result.gated_finals.insert(goal.asString());
        for (const auto &[key, id] : checks)
            if (key.first[0] == 'L' && key.second == "clear")
                result.regular_clears.insert(id);
    }
    if (victory["type"] == "cortex_last" || victory["boss_mode"] == "cortex_last")
    {
        const auto &goals = slot_data["goal_levels"];
        if (!goals.isArray() || goals.size() > 16)
            throw std::runtime_error("Invalid Cortex-last goal bosses");
        for (const auto &goal : goals)
        {
            if (!goal.isString())
                throw std::runtime_error("Invalid Cortex-last goal boss");
            const auto final = goal.asString();
            if (final != "B106" && final != "B205" && final != "B305")
                continue;
            auto &required = result.boss_requirements[final];
            for (char number = '1'; number < final[3]; ++number)
            {
                const auto boss = std::string("B") + final[1] + '0' + number;
                const auto check = checks.find({boss, "clear"});
                if (check == checks.end())
                    throw std::runtime_error("Cortex-last prerequisite clear is missing");
                required.insert(check->second);
            }
        }
    }
    const auto &rules = slot_data["check_requirements"];
    static const auto valid_items = known_items();
    const bool rules_valid = rules.isObject() && rules.size() == checks.size();
    const auto &alternate_rules = slot_data["alternate_check_requirements"];
    bool alternatives_valid = alternate_rules.isObject() && alternate_rules.size() <= checks.size();
    if (alternate_rules.isObject())
    {
        std::set<std::string> check_ids;
        for (const auto &entry : checks) check_ids.insert(std::to_string(entry.second));
        for (const auto &id : alternate_rules.getMemberNames())
            alternatives_valid = alternatives_valid && check_ids.count(id);
    }
    if (!rules_valid)
        result.error = "Invalid check_requirements. Reachable markers hidden";
    {
        const auto &local_sources = slot_data["local_reward_sources"];
        try
        {
            if (!local_sources.isObject() || local_sources.size() > 4 * ingame::max_levels)
                throw std::runtime_error("Invalid local collectible rules");
            for (const auto &id : local_sources.getMemberNames())
            {
                std::size_t used = 0;
                const auto address = std::stoll(id, &used);
                if (used != id.size() || std::to_string(address) != id)
                    throw std::runtime_error("Invalid local collectible identity");
                ingame::local_collectible_item(slot_data, address);
                if (!selected.count(local_sources[id]["level"].asString()))
                    throw std::runtime_error("Local collectible outside selected levels");
                const auto &rule = local_sources[id]["requirements"];
                if (!rule.isArray() || rule.size() > 40)
                    throw std::runtime_error("Invalid local collectible requirements");
                std::map<std::int64_t, unsigned> counts;
                for (const auto &item : rule)
                    if (!item.isInt64() || !valid_items.count(item.asInt64()) ||
                        ++counts[item.asInt64()] > hub_item_limit(item.asInt64()))
                        throw std::runtime_error("Unknown local collectible requirement");
                const auto &alternatives = local_sources[id]["alternate_requirements"];
                if (!alternatives.isArray() || alternatives.size() > 2)
                    throw std::runtime_error("Invalid local collectible routes");
                for (const auto &route : alternatives)
                    item_counts(route, valid_items);
                // reachable vanilla pickups do not activate platforms until actually collected
                const auto item = local_sources[id]["item"].asInt64();
                result.local_reward_items.emplace(address, item);
            }
        }
        catch (const std::exception &e)
        {
            result.error = e.what();
        }
    }
    const bool local_rules_valid = result.error.empty();
    for (const auto &[key, id] : checks)
    {
        std::map<std::int64_t, unsigned> required;
        bool known = rules_valid && local_rules_valid && alternatives_valid;
        if (rules_valid)
        {
            const auto &rule = rules[std::to_string(id)];
            known = known && rule.isArray() && rule.size() <= 40;
            if (known)
                for (const auto &item : rule)
                {
                    if (!item.isInt64() || !valid_items.count(item.asInt64()) ||
                        ++required[item.asInt64()] > hub_item_limit(item.asInt64()))
                    {
                        known = false;
                        break;
                    }
                }
        }
        else
            known = false;
        const auto *level = level_logic(key.first);
        std::vector<std::map<std::int64_t, unsigned>> alternatives;
        if (alternate_rules.isObject() && alternate_rules.isMember(std::to_string(id)))
            try
            {
                const auto &routes = alternate_rules[std::to_string(id)];
                if (!routes.isArray() || routes.size() > 2)
                    throw std::runtime_error("Invalid alternate check routes");
                for (const auto &route : routes)
                    alternatives.push_back(item_counts(route, valid_items));
            }
            catch (const std::exception &error)
            {
                known = false;
                result.error = error.what();
            }
        auto parent = key.first;
        for (const auto &[secret, source] : secret_stages)
            if (key.first == secret)
                parent = source;
        const auto entrance = entrances.find(parent);
        const auto &physical = entrance == entrances.end() ? key.first : entrance->second;
        unsigned campaign = physical[1] - '0';
        unsigned area = hub_area(physical);
        const unsigned native_campaign = key.first[1] - '0';
        if (has_hub(native_campaign) &&
            ((level && level->secret_checks.count(id)) || key.first == "L226" || key.first == "L227"))
        {
            campaign = native_campaign;
            area = secret_warp_room;
        }
        else if (physical == "L326" || physical == "L328" || physical == "L330")
            area = secret_warp_room;
        else if (physical == "L333")
            area = future_tense_platform;
        result.checks.push_back({key, id, level ? level->title : key.first, std::move(required), known,
                                 std::move(alternatives), campaign, area});
        if (!known && result.error.empty())
            result.error = "Unknown check requirements. Affected reachable markers hidden";
    }
    return result;
}

BossCrystalProgress boss_crystal_progress(const CheckRules &rules, const std::string &boss,
                                           const std::set<std::int64_t> &owned)
{
    if (boss.size() != 4 || boss[0] != 'B' || (boss[1] != '2' && boss[1] != '3'))
        return {};
    const auto &crystals = rules.gate_crystals[boss[1] - '1'];
    if (crystals.empty())
        return {};
    return {ingame::owned_rewards(crystals, owned), static_cast<unsigned>(boss[3] - '0') * 5};
}

bool collectible_gate_met(const CheckRules &rules, const std::string &level, const std::string &event,
                          const std::set<std::int64_t> &owned)
{
    if (const auto crystals = boss_crystal_progress(rules, level, owned); crystals.required)
        return crystals.owned >= crystals.required;
    if (rules.gate_relics.empty())
        return true;
    unsigned target = 0;
    if (level == "L326") target = 5;
    if (level == "L307-alternate" || (level == "L307" && event == "extra_gem")) target = 10;
    if (level == "L328") target = 15;
    if (level == "L319-alternate" || (level == "L319" && (event == "gem" || event == "extra_gem"))) target = 20;
    if (level == "L330") target = 25;
    return !target || ingame::owned_rewards(rules.gate_relics, owned) >= target;
}

unsigned requirement_progress(const CheckRules &rules, const std::string &kind,
                              const std::vector<std::pair<std::int64_t, int>> &items,
                              const std::set<std::int64_t> &checked, const std::set<std::int64_t> &pending)
{
    if (kind == "token_hunt")
        return static_cast<unsigned>(std::count_if(items.begin(), items.end(), [](const auto &item) {
            return item.first == 0xcb0000 + 2203;
        }));
    return static_cast<unsigned>(std::count_if(rules.regular_clears.begin(), rules.regular_clears.end(), [&](auto id) {
        return checked.count(id) || pending.count(id);
    }));
}
bool cortex_requirements_met(const CheckRules &rules, const std::vector<std::pair<std::int64_t, int>> &items,
                             const std::set<std::int64_t> &checked, const std::set<std::int64_t> &pending)
{
    return std::all_of(rules.cortex_requirements.begin(), rules.cortex_requirements.end(), [&](const auto &entry) {
        return requirement_progress(rules, entry.first, items, checked, pending) >= entry.second;
    });
}

CheckProgress check_progress(const CheckRules &rules, const std::vector<std::pair<std::int64_t, int>> &items,
                             const std::set<std::int64_t> &checked, const std::set<std::int64_t> &pending,
                             const std::set<std::int64_t> &local_collected)
{
    CheckProgress result;
    result.error = rules.error;
    std::map<std::int64_t, unsigned> owned;
    for (const auto &item : items)
        ++owned[item.first];
    for (const auto &[location, item] : rules.local_reward_items)
        if (local_collected.count(location))
            owned[item] = std::max(owned[item], 1u);
    std::set<std::int64_t> owned_ids;
    for (const auto &[item, count] : owned)
        if (count)
            owned_ids.insert(item);
    const bool frenzy_relics_met = collectible_gate_met(rules, "L319-alternate", "clear", owned_ids);
    static const auto &frenzy_secret_checks = level_logic("L319")->secret_checks;
    for (const auto &rule : rules.checks)
    {
        const auto &key = rule.key;
        const auto id = rule.id;
        const bool known = rule.known;
        const auto &required = rule.required;
        auto &count = result.levels[key.first];
        const auto event = key.second;
        auto *collectible = (event == "gem" || event == "extra_gem") ? &count.collectibles[0]
                            : event == "crystal"                     ? &count.collectibles[1]
                            : event == "relic"                       ? &count.collectibles[2]
                                                                     : nullptr;
        count.title = rule.title;
        const bool done = checked.count(id) || pending.count(id);
        if (!known && result.error.empty())
            result.error = "Unknown check requirements. Affected reachable markers hidden";
        const auto bosses = rules.boss_requirements.find(key.first);
        const bool bosses_cleared = bosses == rules.boss_requirements.end() ||
                                   std::all_of(bosses->second.begin(), bosses->second.end(),
                                               [&](auto boss) { return checked.count(boss) || pending.count(boss); });
        const bool final_ready = !rules.gated_finals.count(key.first) || cortex_requirements_met(rules, items, checked, pending);
        const auto satisfied = [&](const auto &needed) {
            return std::all_of(needed.begin(), needed.end(), [&](const auto &item) { return owned[item.first] >= item.second; });
        };
        const bool frenzy_crate = key.first == "L319" &&
                                  event.rfind("box:", 0) == 0;
        const bool primary_open = frenzy_relics_met || !frenzy_crate || !frenzy_secret_checks.count(id);
        const bool alternate_open = (!frenzy_crate || frenzy_relics_met) &&
                                    (key.first != "L307" || event != "clear" ||
                                     collectible_gate_met(rules, "L307-alternate", event, owned_ids));
        const bool reachable = !done && known && bosses_cleared && final_ready &&
                               collectible_gate_met(rules, key.first, event, owned_ids) &&
                               ((primary_open && satisfied(required)) ||
                                (alternate_open && std::any_of(rule.alternatives.begin(), rule.alternatives.end(), satisfied)));
        count.add(done, reachable, known);
        if (event == "clear")
            count.clears.add(done, reachable, known);
        else if (event.rfind("box:", 0) == 0)
            count.boxes.add(done, reachable, known);
        if (collectible)
            collectible->add(done, reachable, known);
        if (rule.campaign >= 1 && rule.campaign <= 3 && rule.area >= 1 && rule.area <= hub_area_count)
            result.areas[rule.campaign - 1][rule.area - 1].add(done, reachable, known);
        if (reachable)
            result.reachable.insert(id);
    }
    return result;
}

std::set<std::int64_t> box_marker_ids(const CheckProgress &progress,
                                      const std::map<std::pair<std::string, std::string>, std::int64_t> &checks,
                                      const std::set<std::int64_t> &checked, const std::set<std::int64_t> &pending,
                                      bool out_of_logic)
{
    if (!out_of_logic)
        return progress.reachable;
    std::set<std::int64_t> result;
    for (const auto &[key, id] : checks)
        if (key.second.rfind("box:", 0) == 0 && !checked.count(id) && !pending.count(id))
            result.insert(id);
    return result;
}
