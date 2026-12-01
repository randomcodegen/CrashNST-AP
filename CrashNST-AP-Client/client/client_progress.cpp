#include "client_runtime.h"
#include <algorithm>
#include <cctype>
#include <iostream>
#include "crate_catalogue.h"
namespace
{
    struct GemReward
    {
        const char *level;
        unsigned primary, extra;
    };
    constexpr std::array<GemReward, 85> gem_rewards{{
#include "gem_reward_specs.inc"
    }};
    void print_zone(const std::string &slot, const std::string &name, const save_probe::Zone &zone)
    {
        std::cout << "Save " << slot << " zone " << name << ": clears " << zone.completions << ", relic " << zone.relic
                  << ", collectibles 0x" << std::hex << zone.collectibles << std::dec << std::endl;
    }

    using save_probe::level_key;

    std::vector<CheckKey> candidate_checks(const std::string &zone, const save_probe::Zone &record)
    {
        const auto level = level_key(zone);
        if (level.empty())
            return {};
        std::vector<CheckKey> result;
        if (record.completions)
            result.emplace_back(level, "clear");
        const auto reward = std::find_if(gem_rewards.begin(), gem_rewards.end(),
                                         [&](const auto &entry) { return level == entry.level; });
        if (reward != gem_rewards.end())
        {
            if (record.collectibles & reward->primary)
                result.emplace_back(level, "gem");
            if (record.collectibles & reward->extra)
                result.emplace_back(level, "extra_gem");
        }
        if ((level[1] == '2' || level[1] == '3') && (record.collectibles & 0x200))
            result.emplace_back(level, "crystal");
        if (record.relic)
            result.emplace_back(level, "relic");
        if (record.collectibles & ingame::key_pickup_mask(level))
            result.emplace_back(level, "key");
        return result;
    }

    std::set<std::string> save_clears(const save_probe::Zones &zones, char campaign,
                                      const std::set<std::string> &selected)
    {
        std::set<std::string> result;
        for (const auto &[name, zone] : zones)
        {
            const auto level = level_key(name);
            if (zone.completions && selected.count(level) && level[1] == campaign)
                result.insert(level);
        }
        return result;
    }

    bool save_slot_filename(const std::string &name)
    {
        if (name.size() < 10 || name.compare(0, 5, "SAVE_") != 0 || name.compare(name.size() - 4, 4, ".sav") != 0)
            return false;
        return std::all_of(name.begin() + 5, name.end() - 4, [](char digit) { return digit >= '0' && digit <= '9'; });
    }

} // namespace
void ClientRuntime::queue_collectible_checks(const ClientTick &tick, const std::vector<ingame::CollectibleObservation> &observations)
{
    if (!tick.room_ready)
        return;
    std::set<std::int64_t> earned;
    for (const auto &observed : observations)
    {
        const auto spec = ingame::collectible_spec(observed.key);
        if (!spec || !tick.levels.count(spec->key))
            continue;
        if (observed.mask & ingame::key_pickup_mask(spec->key))
        {
            const auto key = tick.checks.find({spec->key, "key"});
            if (key != tick.checks.end())
                earned.insert(key->second);
        }
        for (unsigned i = 0; i < 4; ++i)
            if (spec->items[i] && (observed.mask & spec->masks[i]))
            {
                const auto id = ingame::collectible_location(*spec, i);
                const auto found = tick.checks.find({spec->key, ingame::collectible_events[i]});
                if (found != tick.checks.end() && found->second == id)
                {
                    earned.insert(id);
                }
                else if (session.slot_data()["local_reward_sources"].isMember(std::to_string(id)))
                    session.observe_collectible(id);
            }
    }
    for (auto id : session.queue(earned))
        std::cout << "AP collectible check earned: " << id << '\n';
}

bool ClientRuntime::record_secret_ending(const ClientTick &tick, unsigned campaign)
{
    if (!campaign || !tick.room_ready || !tick.seed_matches || !seed || seed->goals.ending_campaign != campaign ||
        !seed->goals.requires_ending_scene() || session.ending_seen(campaign))
        return false;
    if (campaign == 1)
    {
        if (!ending_items_ready(seed->goals, tick.items))
            return false;
        session.queue({tick.checks.at({"L127", "clear"})});
    }
    session.record_ending(campaign);
    return true;
}

void ClientRuntime::update_saves(ClientTick &tick)
{
    tick.seed_matches = tick.room_ready && (!bound_saves.empty() || (cloud && cloud->ready()));
    if (tick.room_ready && tick.online)
    {
        AP_RoomInfo room{};
        if (AP_GetRoomInfo(&room) == 0 && room.seed_name == session.seed())
        {
            tick.seed_matches = true;
            previous_seed_error.clear();
        }
        else if (previous_seed_error != "AP room seed differs from the active session")
        {
            previous_seed_error = "AP room seed differs from the active session";
            std::cerr << previous_seed_error << std::endl;
        }
    }
    if (tick.status != AP_ConnectionStatus::Authenticated)
    {
        submitted_checks.clear();
        goal_sent = false;
    }

    std::set<std::string> completed_levels;
    if (tick.room_ready)
    {
        const auto queued = session.pending();
        const auto local_clears = session.local_clears();
        for (const auto &[key, id] : tick.checks)
            // server checks can be released, only local events establish a clear.
            if (key.second == "clear" && (queued.count(id) || local_clears.count(id)))
                completed_levels.insert(key.first);
        if (tick.online)
            for (const auto id : queued)
                if (submitted_checks.insert(id).second)
                    AP_SendItem(id);
    }

    std::set<std::int64_t> live_clear_checks;
    if (tick.seed_matches)
        for (const auto &level : tick.live_clears.levels)
            if (const auto check = tick.checks.find({level, "clear"}); check != tick.checks.end())
                live_clear_checks.insert(check->second);
    auto earned_checks = live_clear_checks;
    save_probe::C2SecretExits c2_exits;
    if (!save_dir.empty() && std::filesystem::exists(save_dir))
    {
        try
        {
            for (const auto &entry : std::filesystem::directory_iterator(save_dir))
            {
                if (!entry.is_regular_file())
                    continue;
                const auto slot = entry.path().filename().string();
                if (!save_slot_filename(slot))
                    continue;
                try
                {
                    const bool room_save = (seed ? seed->shuffle : 0) == 2 &&
                                           std::any_of(bound_saves.begin(), bound_saves.end(),
                                                       [&](const auto &bound) { return bound.second == slot; });
                    const auto c2_save = bound_saves.find('2');
                    const bool read_exits = tick.seed_matches && seed && seed->goals.requires_c2_secret_exits() &&
                                            (room_save || (c2_save != bound_saves.end() && c2_save->second == slot));
                    save_probe::C2SecretExits discovered;
                    auto current = save_probe::zones(save_probe::read_file(entry.path()), read_exits ? &discovered : nullptr);
                    c2_exits |= discovered;
                    if (tick.seed_matches)
                    {
                        for (const auto &[campaign, bound_slot] : bound_saves)
                        {
                            if (bound_slot != slot)
                                continue;
                            const auto clears = save_clears(current, campaign, tick.levels);
                            completed_levels.insert(clears.begin(), clears.end());
                            if (room_save)
                                for (char other = '1'; other <= '3'; ++other)
                                {
                                    const auto extra = save_clears(current, other, tick.levels);
                                    completed_levels.insert(extra.begin(), extra.end());
                                }
                        }
                    }
                    const auto previous = previous_zones.find(slot);
                    for (const auto &[name, zone] : current)
                    {
                        if (previous == previous_zones.end())
                        {
                            if (zone.completions || zone.collectibles)
                                print_zone(slot, name, zone);
                        }
                        else
                        {
                            const auto old = previous->second.find(name);
                            if (old == previous->second.end() || old->second != zone)
                                print_zone(slot, name, zone);
                        }
                        if (tick.room_ready)
                        {
                            for (const auto &key : candidate_checks(name, zone))
                            {
                                const auto campaign_binding = bound_saves.find(key.first[1]);
                                if (tick.seed_matches &&
                                    (room_save || (campaign_binding != bound_saves.end() && campaign_binding->second == slot)))
                                {
                                    const auto spec = ingame::collectible_spec(key.first.c_str());
                                    if (spec)
                                        for (unsigned i = 0; i < 4; ++i)
                                            if (key.second == ingame::collectible_events[i])
                                            {
                                                const auto id = ingame::collectible_location(*spec, i);
                                                if (session.slot_data()["local_reward_sources"].isMember(
                                                        std::to_string(id)))
                                                    session.observe_collectible(id);
                                            }
                                }
                                const auto found = tick.checks.find(key);
                                if (found == tick.checks.end() || (key.second != "clear" && tick.checked.count(found->second)))
                                    continue;
                                // received collectibles also set save bits.
                                // pickup events alone only award the location
                                if (session.slot_data()["collectible_locations"].isMember(
                                        std::to_string(found->second)))
                                    continue;
                                const auto bound = bound_saves.find(key.first[1]);
                                if (tick.seed_matches &&
                                    (room_save || (bound != bound_saves.end() && bound->second == slot)))
                                {
                                    earned_checks.insert(found->second);
                                }
                                else if (displayed_candidates[slot].insert(found->second).second)
                                {
                                    std::cout << "Candidate AP check " << found->second << " (" << key.first << ' '
                                              << key.second << ") from " << slot << " (read-only, not sent)"
                                              << std::endl;
                                }
                            }
                        }
                    }
                    previous_zones[slot] = std::move(current);
                    previous_save_errors.erase(slot);
                }
                catch (const std::exception &error)
                {
                    if (previous_save_errors[slot] != error.what())
                    {
                        std::cerr << "Save " << slot << " probe: " << error.what() << std::endl;
                        previous_save_errors[slot] = error.what();
                    }
                }
            }
        }
        catch (const std::exception &error)
        {
            if (previous_save_errors[""] != error.what())
            {
                std::cerr << "Save directory: " << error.what() << std::endl;
                previous_save_errors[""] = error.what();
            }
        }
    }
    try
    {
        if (!earned_checks.empty())
            for (auto id : session.queue(earned_checks))
            {
                std::cout << (live_clear_checks.count(id) ? "AP native clear earned: " : "AP save check earned: ") << id << '\n';
                if (tick.online && submitted_checks.insert(id).second)
                    AP_SendItem(id);
            }
    }
    catch (const std::exception &error)
    {
        if (previous_save_errors["persistence"] != error.what())
            std::cerr << "Save check persistence: " << error.what() << std::endl;
        previous_save_errors["persistence"] = error.what();
    }
    tick.c2_exits = c2_exits;
    const auto *goals = tick.room_ready && seed ? &seed->goals : nullptr;
    if (!tick.seed_matches || !goals)
    {
        goal_sent = false;
        previous_goal_progress.clear();
    }
    std::string goal_hud;
    if (goals && tick.seed_matches)
    {
        const bool ending_seen = goals->requires_ending_scene() && session.ending_seen(goals->ending_campaign);
        if (goals->ending_campaign)
        {
            const auto target = goals->ending_campaign == 1 ? 20u : goals->ending_rewards.size();
            const auto owned = goal_progress(*goals, completed_levels, tick.checks, tick.checked, tick.items);
            const bool secret_exits = goals->requires_c2_secret_exits();
            goal_hud = (secret_exits ? "" : "Secret ending: ") +
                       std::to_string(std::min<std::size_t>(owned, target)) + '/' + std::to_string(target) +
                       (goals->ending_campaign == 1 ? " gems" : " collectibles");
            if (secret_exits)
                goal_hud += " | " + std::to_string(c2_exits.count()) + '/' + std::to_string(c2_exits.size()) + " secret exits";
            if (goals->requires_ending_scene() && !ending_seen &&
                goals_complete(*goals, completed_levels, tick.checks, tick.checked, tick.items, c2_exits, true))
                goal_hud += "\nWatch the secret ending";
        }
        else if (goals->type != "cortex" && goals->type != "all_bosses" && goals->type != "cortex_last" && goals->type != "cortex_requirements")
        {
            const auto count = goal_progress(*goals, completed_levels, tick.checks, tick.checked, tick.items);
            if (goals->type == "token_hunt")
                goal_hud = "AP Tokens: " + std::to_string(count) + '/' + std::to_string(goals->required);
            const auto progress = std::to_string(count) + '/' + std::to_string(goals->required) +
                                  (goals->type == "token_hunt" ? " AP Tokens received"
                                                               : " distinct regular levels cleared and acknowledged");
            if (previous_goal_progress['G'] != progress)
                print_console("AP goal: " + progress, false);
            previous_goal_progress['G'] = progress;
        }
        if (goals->type == "all_bosses" || goals->type == "cortex_last" || goals->type == "cortex_requirements")
            goal_hud = "Bosses: " +
                       std::to_string(goal_progress(*goals, completed_levels, tick.checks, tick.checked, tick.items)) +
                       '/' + std::to_string(goals->levels.size());
        if (goals->type == "cortex_requirements")
        {
            for (const auto &[kind, target] : goals->requirements)
                goal_hud += std::string(kind == "token_hunt" ? " | Tokens:" : " | Exits:") +
                            std::to_string(requirement_progress(seed->rules, kind, tick.items, tick.checked)) + '/' +
                            std::to_string(target);
            if (previous_goal_progress['G'] != goal_hud)
                print_console("AP goal: " + goal_hud + ". All unlock requirements are required before Cortex.", false);
            previous_goal_progress['G'] = goal_hud;
        }
        if (!seed->rules.gate_crystals[1].empty() || !seed->rules.gate_crystals[2].empty())
        {
            const auto owned = ingame::owned_items(tick.items);
            for (const auto *boss : {"B205", "B305"})
            {
                if (!goals->levels.count(boss))
                    continue;
                const auto crystals = boss_crystal_progress(seed->rules, boss, owned);
                if (!crystals.required)
                    continue;
                if (!goal_hud.empty())
                    goal_hud += '\n';
                goal_hud += std::string("Crash ") + boss[1] + " Cortex crystals: " +
                            std::to_string(crystals.owned) + '/' + std::to_string(crystals.required);
            }
        }
        for (char campaign = '1'; campaign <= '3'; ++campaign)
        {
            unsigned total = 0, cleared = 0;
            for (const auto &level : goals->levels)
                if (level[1] == campaign)
                {
                    ++total;
                    const auto check = tick.checks.find({level, "clear"});
                    cleared += completed_levels.count(level) && check != tick.checks.end() &&
                               tick.checked.count(check->second);
                }
            if (!total)
                continue;
            const auto bound = bound_saves.find(campaign);
            const auto progress = std::to_string(cleared) + '/' + std::to_string(total) +
                                  (goals->ending_campaign == 1 ? " Great Hall clears acknowledged" : " goal bosses cleared and acknowledged") +
                                  (bound == bound_saves.end() ? ". Campaign save is not bound" : "");
            if (previous_goal_progress[campaign] != progress)
                print_console(std::string("Crash ") + campaign + " goal: " + progress, false);
            previous_goal_progress[campaign] = progress;
        }
        if (tick.online && !goal_sent &&
            goals_complete(*goals, completed_levels, tick.checks, tick.checked, tick.items, c2_exits, ending_seen))
        {
            AP_StoryComplete();
            goal_sent = true;
            print_console("AP goal sent: " + goals->type + " victory condition completed.", false);
        }
    }
    if (box_markers)
        box_markers->goal(goal_hud);
}

void ClientRuntime::drain_crates(ClientTick &tick)
{
    if (crate_events)
    {
        try
        {
            for (auto event : crate_events->drain())
            {
                std::transform(event.zone.begin(), event.zone.end(), event.zone.begin(),
                               [](unsigned char c) { return std::tolower(c); });
                auto zone = event.zone;
                if (zone.rfind("maps/", 0) == 0)
                    zone = zone.substr(5);
                const auto level = level_key(zone);
                if (!tick.seed_matches || !tick.levels.count(level))
                    continue;
                const auto spec = std::find_if(std::begin(box_specs), std::end(box_specs), [&](const auto &box) {
                    return level == box.level && event.name == box.name && event.position == box.position;
                });
                if (spec == std::end(box_specs))
                    continue;
                const auto check = tick.checks.find({level, spec->event_name()});
                if (check == tick.checks.end() || check->second != spec->id)
                    continue;
                crate_checks.insert(check->second);
            }
        }
        catch (const std::exception &error)
        {
            if (crate_error != error.what())
                std::cerr << "Box observer: " << error.what() << std::endl;
            crate_error = error.what();
            crate_events.reset();
            gem_cache = {};
        }
    }
    if (tick.seed_matches && !crate_checks.empty())
    {
        try
        {
            for (auto id : session.queue(crate_checks))
            {
                std::cout << "AP box check earned: " << id << std::endl;
                if (tick.online && submitted_checks.insert(id).second)
                    AP_SendItem(id);
            }
            crate_checks.clear();
        }
        catch (const std::exception &error)
        {
            // drained events must survive a failed disk write so the next pass can retry
            if (crate_error != error.what())
                std::cerr << "Box persistence: " << error.what() << std::endl;
            crate_error = error.what();
        }
    }
}
