"""NST Trilogy world"""

import hashlib
from collections import Counter

from BaseClasses import Item, ItemClassification, Location, Region
from worlds.AutoWorld import World
from .Options import CrashOptions
from .data import (
    GAME,
    PROTOCOL,
    COLLECTIBLE_PROTOCOL,
    CHARACTER_PROTOCOL,
    CHARACTER_ITEMS,
    character_requirement,
    LEVELS,
    CATALOGUE_LEVELS,
    ITEMS,
    LOCATIONS,
    FINALS,
    GEMS,
    ABILITIES,
    FILLER,
    BY_KEY,
    check_category,
    checks,
    requirements,
    CRATES,
    CHECK_CATALOGUE,
    slot_checks,
    select_crates,
    level_pools,
    VANILLA_REWARDS,
    VANILLA_ITEMS,
    breakable_crate,
    crate_event,
    crate_location,
    TOKEN,
    validate_victory_goal,
    SECRET_SOURCES,
    SECRET_CHECKS,
    SECRET_CRATE_EVENTS,
    FUTURE_FRENZY_SECRET_CRATES,
    ALTERNATE_SOURCES,
    C2_SECRET_EXIT_SOURCES,
    GREAT_HALL_GEMS,
    EVENT_IDS,
    check_routes,
    lock_requirements,
    hub_area,
    valid_requirement_counts,
    validate_level_placements,
    ENDING_TYPES,
    collectible_gate,
    collectible_names,
    ending_items,
    hub_requirements,
    C3_RELIC_ENTRANCES,
)


class CrashItem(Item):
    game = GAME


class CrashLocation(Location):
    game = GAME


CAMPAIGN_SETS = {
    0: (1, 2, 3),
    1: (1,),
    2: (2,),
    3: (3,),
    4: (1, 2),
    5: (1, 3),
    6: (2, 3),
}


class CrashWorld(World):
    """NST integration with selectable campaigns and checks"""

    game = GAME
    options_dataclass = CrashOptions
    item_name_to_id = ITEMS
    location_name_to_id = LOCATIONS
    ut_can_gen_without_yaml = True
    required_client_version = (1, 1, 0)

    def create_item(self, name):
        classification = (
            ItemClassification.filler
            if name in (*FILLER, "Nothing")
            else ItemClassification.progression
        )
        if name in VANILLA_ITEMS and name not in getattr(
            self, "counted_collectibles", ()
        ):
            classification = ItemClassification.useful
        return CrashItem(name, classification, ITEMS[name], self.player)

    def get_filler_item_name(self):
        return self.random.choice(FILLER)

    @staticmethod
    def interpret_slot_data(slot_data):
        # forward slot_data to Universal Tracker
        return slot_data

    def lock_requirements(self, names):
        return lock_requirements(
            names, self.level_placements, self.hub_area_locks, self.level_access_locks
        )

    def requirements(self, level, event):
        return self.lock_requirements(
            requirements(level, event, self.character_lock_start())
        )

    def box_requirements(self, level, event="box:"):
        return self.requirements(level, event)

    def character_lock_start(self):
        return self.starting_character if self.shuffle_characters else 0

    def check_routes(self, level, event):
        return check_routes(
            level,
            event,
            self.level_placements,
            self.hub_area_locks,
            self.level_access_locks,
            self.character_lock_start(),
        )

    def future_frenzy_secret_open(self, state):
        if self.level_access_locks and not state.has(
            f"{BY_KEY['L319'].name} - Access", self.player
        ):
            return False
        return (
            not self.secret_relic_locks
            or state.count_from_list_unique(self.gate_items[3, "relic"], self.player)
            >= C3_RELIC_ENTRANCES["L319-alternate"]
        )

    def location_rule(self, level, event, address, *, normal_only=False):
        if self.tracker_slot is None:
            routes = self.check_routes(level, event)
        elif address in self.tracker_rules:
            routes = [
                self.tracker_rules[address],
                *(
                    tuple(self.item_id_to_name[item] for item in needed)
                    for needed in self.tracker_slot["alternate_check_requirements"].get(
                        str(address), []
                    )
                ),
            ]
        else:
            source = self.tracker_slot["local_reward_sources"][str(address)]
            routes = [
                tuple(self.item_id_to_name[item] for item in needed)
                for needed in [
                    source["requirements"],
                    *source["alternate_requirements"],
                ]
            ]
        routes = tuple(
            Counter(needed) for needed in (routes[:1] if normal_only else routes)
        )
        if level.key == "L319" and event.startswith("box:"):
            if address in FUTURE_FRENZY_SECRET_CRATES:
                return lambda state: self.future_frenzy_secret_open(
                    state
                ) and state.has_all_counts(routes[0], self.player)
            if len(routes) > 1:
                normal, secret = routes
                return lambda state: (
                    state.has_all_counts(normal, self.player)
                    or (
                        self.future_frenzy_secret_open(state)
                        and state.has_all_counts(secret, self.player)
                    )
                )
        if (
            (level.key, event) == ("L307", "clear")
            and len(routes) > 1
            and self.secret_relic_locks
        ):
            normal, *secret = routes
            relics = self.gate_items[3, "relic"]
            target = C3_RELIC_ENTRANCES["L307-alternate"]
            return lambda state: (
                state.has_all_counts(normal, self.player)
                or (
                    state.count_from_list_unique(relics, self.player) >= target
                    and any(
                        state.has_all_counts(needed, self.player) for needed in secret
                    )
                )
            )
        gate = collectible_gate(
            level.key, event, self.boss_crystal_locks, self.secret_relic_locks
        )
        names = self.gate_items.get(gate[:2], ()) if gate else ()
        target = gate[2] if gate else 0
        return lambda state: (
            state.count_from_list_unique(names, self.player) >= target
            and any(state.has_all_counts(needed, self.player) for needed in routes)
        )

    def prepare_collectible_goals(self, selected):
        kind = self.victory_goal["type"]
        self.ending_campaign = (
            ENDING_TYPES.index(kind) + 1 if kind in ENDING_TYPES else 0
        )
        if self.ending_campaign and self.ending_campaign not in self.enabled_campaigns:
            raise ValueError("The secret ending's campaign hub must be active")
        self.ending_rewards = (
            ending_items(self.ending_campaign, selected)
            if self.ending_campaign
            else frozenset()
        )
        if self.ending_campaign == 1 and len(self.ending_rewards) < GREAT_HALL_GEMS:
            raise ValueError(
                "Crash 1's secret ending requires at least 20 gems in the selected level pool"
            )
        self.ending_hub = (
            hub_requirements(FINALS[self.ending_campaign - 1])
            if self.ending_campaign and self.hub_area_locks
            else ()
        )
        self.ending_exits = (
            {
                key: f"{BY_KEY[key].name} Secret Exit Used"
                for key in C2_SECRET_EXIT_SOURCES
            }
            if self.ending_campaign == 2
            else {}
        )
        self.ending_scene_item = (
            f"Crash {self.ending_campaign} Secret Ending Seen"
            if self.ending_campaign
            else ""
        )
        self.gate_items = {}
        for level in self.active_levels:
            for event, _, _ in checks(level):
                gate = collectible_gate(
                    level.key, event, self.boss_crystal_locks, self.secret_relic_locks
                )
                if gate:
                    campaign, category, target = gate
                    group = (campaign, category)
                    if group not in self.gate_items:
                        self.gate_items[group] = collectible_names(
                            campaign, (category,), selected
                        )
                    if len(self.gate_items[group]) < target:
                        raise ValueError(
                            f"{level.name} needs {target} Crash {campaign} {category}s. Expand the level pool or disable the lock option."
                        )
        self.counted_collectibles = self.ending_rewards.union(*self.gate_items.values())
        self.local_progression_rewards = self.counted_collectibles.union(GEMS)

    def _load_tracker_slot(self):
        """Rebuild tracker state from the server slot without rerolling the seed."""
        slot = self.tracker_slot
        if slot.get("protocol") not in (
            PROTOCOL,
            COLLECTIBLE_PROTOCOL,
            CHARACTER_PROTOCOL,
        ):
            raise ValueError("Unsupported NST tracker slot protocol")
        self.starting_character = slot.get("starting_character", 0)
        self.shuffle_characters = slot.get("shuffle_characters", False)
        if slot["protocol"] == CHARACTER_PROTOCOL:
            if (
                type(self.starting_character) is not int
                or self.starting_character not in CHARACTER_ITEMS
                or type(slot.get("shuffle_characters")) is not bool
            ):
                raise ValueError("Invalid NST tracker character settings")
        elif "starting_character" in slot or "shuffle_characters" in slot:
            raise ValueError("Character settings require the current tracker protocol")
        for name in ("hub_area_locks", "level_access_locks"):
            if type(slot.get(name)) is not bool:
                raise ValueError("Invalid NST tracker lock settings")
            setattr(self, name, slot[name])
        selected = slot["selected_levels"]
        if (
            not isinstance(selected, list)
            or not selected
            or len(set(selected)) != len(selected)
            or any(key not in BY_KEY for key in selected)
        ):
            raise ValueError("Invalid NST tracker level selection")
        self.active_levels = [BY_KEY[key] for key in selected]
        self.goal_levels = slot.get("goal_levels")
        self.victory_goal = validate_victory_goal(
            selected, self.goal_levels, slot.get("victory_goal")
        )
        self.enabled_campaigns = tuple(slot["selected_campaigns"])
        if self.enabled_campaigns not in CAMPAIGN_SETS.values():
            raise ValueError("Invalid NST tracker campaigns")
        for name in ("boss_crystal_locks", "secret_relic_locks", "key_checks"):
            value = slot.get(name, False)
            if type(value) is not bool or (
                value and slot["protocol"] < COLLECTIBLE_PROTOCOL
            ):
                raise ValueError("Invalid NST tracker collectible settings")
            setattr(self, name, value)
        if (
            (
                self.victory_goal["type"] in ENDING_TYPES
                and slot["protocol"] < COLLECTIBLE_PROTOCOL
            )
            or (("L127" in selected) != (self.victory_goal["type"] == ENDING_TYPES[0]))
            or (self.secret_relic_locks and 3 not in self.enabled_campaigns)
        ):
            raise ValueError("Invalid NST tracker secret ending or relic locks")
        self.prepare_collectible_goals(set(selected))
        self.level_placements = slot["level_placements"]
        validate_level_placements(
            selected,
            self.level_placements,
            self.enabled_campaigns,
            slot["level_shuffle"],
        )
        if self.secret_relic_locks and any(
            self.level_placements.get(key, key) != key for key in C3_RELIC_ENTRANCES
        ):
            raise ValueError("Relic-locked entrances require their original stages")
        catalogue = CHECK_CATALOGUE
        crates = {
            str(crate["id"]): crate for crate in CRATES if crate["level"] in selected
        }
        server_checks = slot_checks(slot)
        if not isinstance(server_checks, dict) or any(
            address not in catalogue
            or catalogue[address] != check
            or check["level"] not in selected
            for address, check in server_checks.items()
        ):
            raise ValueError("Invalid NST tracker locations")
        for level in ("L115", "L124"):
            if (str(EVENT_IDS[level, "key"]) in server_checks) != (
                self.key_checks and level in selected
            ):
                raise ValueError("Invalid NST tracker key checks")
        rules = slot["check_requirements"]
        if (
            not isinstance(rules, dict)
            or set(rules) != set(server_checks)
            or any(
                not isinstance(needed, list)
                or not 0 <= len(needed) <= 40
                or any(
                    type(item) is not int or item not in self.item_id_to_name
                    for item in needed
                )
                or not valid_requirement_counts(
                    self.item_id_to_name[item] for item in needed
                )
                for needed in rules.values()
            )
        ):
            raise ValueError("Invalid NST tracker requirements")
        self.tracker_rules = {
            int(address): tuple(self.item_id_to_name[item] for item in needed)
            for address, needed in rules.items()
        }
        alternatives = slot.get("alternate_check_requirements")
        if type(alternatives) is not dict or set(alternatives) - set(server_checks):
            raise ValueError("Invalid NST alternate check routes")

        def valid_alternatives(routes):
            return (
                type(routes) is list
                and len(routes) <= 2
                and all(
                    type(needed) is list
                    and len(needed) <= 40
                    and all(
                        type(item) is int and item in self.item_id_to_name
                        for item in needed
                    )
                    and valid_requirement_counts(
                        self.item_id_to_name[item] for item in needed
                    )
                    for needed in routes
                )
            )

        if any(not valid_alternatives(routes) for routes in alternatives.values()):
            raise ValueError("Invalid NST alternate check requirements")
        self.active_checks = {int(address) for address in server_checks}
        if self.victory_goal.get("requirements", {}).get("token_hunt", 0) > len(
            self.active_checks
        ) or (
            self.victory_goal["type"] == "token_hunt"
            and self.victory_goal["required"] > len(self.active_checks)
        ):
            raise ValueError("Token target exceeds selected checks")
        self.active_crates = [
            crate for address, crate in crates.items() if address in server_checks
        ]
        self.locked_collectibles = {}
        self.local_reward_sources = {}
        if not isinstance(slot.get("collectible_locations"), dict) or not isinstance(
            slot.get("local_reward_sources"), dict
        ):
            raise ValueError(
                "Unsupported NST collectible data. Generate a seed with the current APWorld"
            )
        for address, source in slot["local_reward_sources"].items():
            if (
                address not in catalogue
                or address in server_checks
                or int(address) not in VANILLA_REWARDS
                or not isinstance(source, dict)
                or {key: source.get(key) for key in ("level", "event")}
                != catalogue[address]
                or source["level"] not in selected
                or source.get("item") != ITEMS.get(VANILLA_REWARDS.get(int(address)))
                or not isinstance(source.get("requirements"), list)
                or len(source["requirements"]) > 40
                or any(
                    type(item) is not int or item not in self.item_id_to_name
                    for item in source["requirements"]
                )
                or not valid_requirement_counts(
                    self.item_id_to_name[item] for item in source["requirements"]
                )
                or not valid_alternatives(source.get("alternate_requirements"))
            ):
                raise ValueError("Invalid NST tracker local collectible")
            self.local_reward_sources[int(address)] = VANILLA_REWARDS[int(address)]

    def generate_early(self):
        self.tracker_slot = getattr(self.multiworld, "re_gen_passthrough", {}).get(GAME)
        if self.tracker_slot is not None:
            self._load_tracker_slot()
            return
        self.hub_area_locks = bool(self.options.hub_area_locks.value)
        self.level_access_locks = bool(self.options.level_access_locks.value)
        self.shuffle_characters = bool(self.options.shuffle_characters.value)
        self.starting_character = self.options.starting_character.value or int(
            self.shuffle_characters
        )
        rewards = self.options.collectible_rewards.modes()
        self.vanilla_collectibles = {
            key: mode == "vanilla" for key, mode in rewards.items()
        }
        self.selected_collectibles = {}
        self.local_reward_sources = {}
        self.shuffled_collectibles = {}
        self.precollected_collectibles = {}
        self.locked_collectibles = {}
        self.enabled_campaigns = CAMPAIGN_SETS[self.options.active_hubs.value]
        self.boss_crystal_locks = bool(self.options.boss_crystal_locks.value)
        self.secret_relic_locks = (
            bool(self.options.secret_relic_locks.value) and 3 in self.enabled_campaigns
        )
        self.key_checks = bool(self.options.key_checks.value)
        pools = level_pools(self.options.level_pool.value)
        self.available_level_pool = {
            f"crash_{game}": [level.key for level in pools.get(game, ())]
            for game in (1, 2, 3)
        }
        self.level_placements = self.select_pool_placements(pools)
        chosen = set(self.level_placements.values())
        chosen.update(key for key in FINALS if int(key[1]) in self.enabled_campaigns)
        chosen.update(
            level.key
            for game in self.enabled_campaigns
            for level in pools.get(game, ())
            if level.key.startswith("B")
        )
        goal = self.options.goal.value
        requirements = self.options.cortex_requirements.value
        if requirements and goal > 3:
            raise ValueError("Cortex Unlock Requirements need a Cortex goal")
        all_bosses = goal <= 3 and bool(self.options.require_all_bosses.value)
        if goal == 0:
            self.goal_levels = [key for key in FINALS if key in chosen]
        elif goal <= 3:
            self.goal_levels = [FINALS[goal - 1]]
        elif goal == 6:
            self.goal_levels = ["L127"]
            chosen.add("L127")
            self.level_placements["L127"] = "L127"
        elif goal in (7, 8):
            self.goal_levels = [FINALS[goal - 6]]
        else:
            self.goal_levels = []
        if any(
            BY_KEY[key].campaign not in self.enabled_campaigns
            for key in self.goal_levels
        ):
            raise ValueError("The goal hub must be active")
        if all_bosses:
            goal_campaigns = {BY_KEY[key].campaign for key in self.goal_levels}
            self.goal_levels = [
                level.key
                for level in LEVELS
                if level.key.startswith("B") and level.campaign in goal_campaigns
            ]
            chosen.update(self.goal_levels)
        self.active_levels = [
            level for level in CATALOGUE_LEVELS if level.key in chosen
        ]
        if goal == 4 or "level_clears" in requirements:
            self.options.goal_count.value = min(
                self.options.goal_count.value,
                sum(level.key.startswith("L") for level in self.active_levels),
            )
        if goal <= 3:
            victory = {
                "type": (
                    "cortex_last"
                    if self.options.require_all_bosses.value == 2
                    else "all_bosses" if all_bosses else "cortex"
                ),
                "required": 0,
            }
        elif goal == 4:
            victory = {
                "type": "level_clears",
                "required": self.options.goal_count.value,
            }
        elif goal == 5:
            # create_items sets the final token target once filler capacity is known.
            victory = {"type": "token_hunt", "required": 1}
        else:
            victory = {
                "type": ENDING_TYPES[goal - 6],
                "required": GREAT_HALL_GEMS if goal == 6 else 0,
            }
        if requirements:
            victory = {
                "type": "cortex_requirements",
                "required": 0,
                "boss_mode": victory["type"],
                "requirements": {
                    name: self.options.goal_count.value if name == "level_clears" else 1
                    for name in sorted(requirements)
                },
            }
        self.victory_goal = validate_victory_goal(chosen, self.goal_levels, victory)
        self.prepare_collectible_goals(chosen)
        self.level_placements.update(
            (key, key) for key in chosen if key.startswith("B")
        )
        self.movement_styles = (
            {
                level.key: 1
                + int.from_bytes(
                    hashlib.sha256(
                        f"{self.multiworld.seed}/{self.player}/crashsanity/{level.key}".encode()
                    ).digest()[:4],
                    "big",
                )
                % 3
                for level in self.active_levels
                if level.key.startswith("L") and level.key != "L127"
            }
            if self.options.crashsanity.value
            else {}
        )
        self.starting_levels = []
        for game in self.enabled_campaigns:
            entrances = [
                key
                for key in self.level_placements
                if BY_KEY[key].campaign == game
                and key.startswith("L")
                and key != "L127"
                and key not in SECRET_SOURCES
                and not (self.secret_relic_locks and key in C3_RELIC_ENTRANCES)
                and not character_requirement(
                    self.level_placements[key], self.character_lock_start()
                )
            ]
            entrances.sort(key=hub_area)
            # fill the earliest hub areas before granting access to later areas
            self.starting_levels.extend(
                self.level_placements[key]
                for key in entrances[: self.options.starting_levels.value]
            )
        choices = {
            "white_gem": self.options.white_gem_checks.value,
            "colored_gem": self.options.colored_gem_checks.value,
            "crystal": self.options.crystal_checks.value,
            "relic": self.options.relic_checks.value,
        }
        groups = {category: [] for category in choices}
        self.active_checks = set()
        for level in self.active_levels:
            for event, _, address in checks(level):
                if event == "key" and not self.key_checks:
                    continue
                category = check_category(level, event)
                if category == "clear":
                    self.active_checks.add(address)
                else:
                    groups[category].append(address)
        for category, addresses in groups.items():
            ranked = sorted(
                addresses,
                key=lambda address: hashlib.sha256(
                    f"{self.multiworld.seed}/{self.player}/{address}".encode()
                ).digest(),
            )
            percentage = choices[category]
            quota = (len(ranked) * percentage + 99) // 100
            selected = ranked[:quota]
            option = {
                "white_gem": "white_gems",
                "colored_gem": "colored_gems",
                "crystal": "power_crystals",
                "relic": "relics",
            }[category]
            self.active_checks.update(selected)
            self.selected_collectibles.update(
                (address, VANILLA_REWARDS[address]) for address in selected
            )
            self.local_reward_sources.update(
                (address, VANILLA_REWARDS[address]) for address in ranked[quota:]
            )
            if rewards[option] == "precollected":
                self.precollected_collectibles.update(
                    (address, VANILLA_REWARDS[address]) for address in ranked[quota:]
                )
            if not self.vanilla_collectibles[option]:
                self.shuffled_collectibles.update(
                    (address, VANILLA_REWARDS[address]) for address in selected
                )
        pool = {
            str(crate["id"]): crate
            for crate in CRATES
            if crate["level"] in chosen and breakable_crate(crate)
        }
        percentage = self.options.boxsanity.value
        sample = select_crates(
            pool, percentage, f"{self.multiworld.seed}/{self.player}/boxes"
        )
        self.active_crates = [pool[key] for key in sample]
        self.active_checks.update(crate["id"] for crate in self.active_crates)

    def select_pool_placements(self, pools):
        """draw one total level selection and fit it into the active hubs"""
        shuffle = self.options.level_shuffle.value
        fixed = set(SECRET_SOURCES)
        if self.secret_relic_locks:
            fixed.update(key for key in C3_RELIC_ENTRANCES if "-" not in key)
        entrances = {}
        for game in self.enabled_campaigns:
            keys = [
                level.key
                for level in LEVELS
                if level.campaign == game
                and level.key.startswith("L")
                and level.key not in fixed
            ]
            entrances[game] = self.random.sample(keys, len(keys))
        entrances = [
            keys[index]
            for index in range(max(map(len, entrances.values())))
            for keys in entrances.values()
            if index < len(keys)
        ]
        candidates = [
            level.key
            for game in (1, 2, 3)
            for level in pools.get(game, ())
            if level.key.startswith("L")
            and (shuffle == 2 or level.campaign in self.enabled_campaigns)
        ]
        allowed = set(candidates)
        ranked = self.random.sample(candidates, len(candidates))
        # when hubs are the limit, reserve space for secret paths before ordinary stages
        if self.options.level_count.value > len(entrances):
            ranked.sort(key=lambda key: key not in SECRET_SOURCES)
        sources = {**SECRET_SOURCES, **ALTERNATE_SOURCES}
        chosen = set()
        for key in ranked:
            family = {key}
            while any(
                member in sources and sources[member] not in family for member in family
            ):
                family.update(
                    sources[member] for member in tuple(family) if member in sources
                )
            combined = chosen | family
            if (
                family <= allowed
                and len(combined) <= self.options.level_count.value
                and len(combined - fixed) <= len(entrances)
            ):
                chosen = combined
        if not chosen:
            raise ValueError(
                "Level Pool has no playable selection. Keep secret-route source levels "
                "in the pool, increase Level Count, or use Across Campaigns shuffle."
            )
        placements = {key: key for key in sorted(chosen)}
        if shuffle:
            groups = (
                [self.enabled_campaigns]
                if shuffle == 2
                else [(game,) for game in self.enabled_campaigns]
            )
            for games in groups:
                destinations = [
                    key
                    for key in chosen
                    if key not in fixed and (shuffle == 2 or int(key[1]) in games)
                ]
                destinations.sort(
                    key=lambda key: hashlib.sha256(
                        f"{self.multiworld.seed}/{self.player}/level_shuffle/{shuffle}/{key}".encode()
                    ).digest()
                )
                physical = entrances if shuffle == 2 else sorted(destinations)
                for destination in destinations:
                    placements.pop(destination)
                placements.update(zip(physical, destinations))
        return placements

    def create_regions(self):
        menu = Region("Menu", self.player, self.multiworld)
        self.multiworld.regions.append(menu)
        if self.ending_scene_item:
            ending = CrashLocation(
                self.player,
                f"Crash {self.ending_campaign} - Secret Ending Event",
                None,
                menu,
            )
            ending.access_rule = self.ending_requirements_met
            ending.place_locked_item(
                CrashItem(
                    self.ending_scene_item,
                    ItemClassification.progression,
                    None,
                    self.player,
                )
            )
            menu.locations.append(ending)
        entrances = {
            destination: source for source, destination in self.level_placements.items()
        }
        for level in self.active_levels:
            region = Region(level.name, self.player, self.multiworld)
            self.multiworld.regions.append(region)
            entry_rule = self.location_rule(
                level,
                "clear",
                EVENT_IDS[level.key, "clear"],
                normal_only=level.key == "L307",
            )
            bosses = tuple(
                f"{BY_KEY[key].name} Defeated"
                for key in self.goal_levels
                if self.victory_goal.get("boss_mode", self.victory_goal["type"])
                == "cortex_last"
                and level.key in FINALS
                and level.key in self.goal_levels
                and key not in FINALS
                and BY_KEY[key].campaign == level.campaign
            )
            menu.connect(
                region,
                name=f"{BY_KEY[entrances[level.key]].name} Entrance",
                rule=lambda state, entry_rule=entry_rule, bosses=bosses, final=(
                    level.key in FINALS and level.key in self.goal_levels
                ): (
                    entry_rule(state)
                    and state.has_all(bosses, self.player)
                    and (not final or self.cortex_requirements_met(state))
                ),
            )
            if level.key == "L319":
                menu.connect(
                    region,
                    name=f"{level.name} Secret Entrance",
                    rule=self.future_frenzy_secret_open,
                )
            elif level.key == "L307":
                address = EVENT_IDS[level.key, "extra_gem"]
                if (
                    self.tracker_slot is None
                    or address in self.tracker_rules
                    or str(address) in self.tracker_slot.get("local_reward_sources", {})
                ):
                    menu.connect(
                        region,
                        name=f"{level.name} Secret Entrance",
                        rule=self.location_rule(level, "extra_gem", address),
                    )
            for event, name, address in checks(level):
                if (
                    address in self.local_reward_sources
                    and self.local_reward_sources[address]
                    in self.local_progression_rewards
                ):
                    location = CrashLocation(
                        self.player, f"{name} - Local Pickup Event", None, region
                    )
                    location.access_rule = self.location_rule(level, event, address)
                    location.place_locked_item(
                        CrashItem(
                            self.local_reward_sources[address],
                            ItemClassification.progression,
                            None,
                            self.player,
                        )
                    )
                    region.locations.append(location)
                if address not in self.active_checks:
                    continue
                location = CrashLocation(self.player, name, address, region)
                location.access_rule = self.location_rule(level, event, address)
                region.locations.append(location)
                category = {
                    "crystal": "power_crystals",
                    "white_gem": "white_gems",
                    "colored_gem": "colored_gems",
                    "relic": "relics",
                }.get(check_category(level, event))
                if (
                    self.tracker_slot is None
                    and category
                    and self.vanilla_collectibles[category]
                ):
                    reward = VANILLA_REWARDS[address]
                    location.place_locked_item(self.create_item(reward))
                    self.locked_collectibles[address] = reward
            for crate in self.active_crates:
                if crate["level"] != level.key:
                    continue
                location = CrashLocation(
                    self.player, crate_location(crate), crate["id"], region
                )
                location.access_rule = self.location_rule(
                    level, crate_event(crate), crate["id"]
                )
                region.locations.append(location)
            if level.key in self.ending_exits:
                exit_event = CrashLocation(
                    self.player, f"{level.name} - Secret Exit Event", None, region
                )
                needed = Counter(self.requirements(level, "clear"))
                exit_event.access_rule = (
                    lambda state, needed=needed: state.has_all_counts(
                        needed, self.player
                    )
                )
                exit_event.place_locked_item(
                    CrashItem(
                        self.ending_exits[level.key],
                        ItemClassification.progression,
                        None,
                        self.player,
                    )
                )
                region.locations.append(exit_event)
            if level.key in self.goal_levels:
                victory = CrashLocation(
                    self.player, f"{level.name} - Victory Event", None, region
                )
                needed = self.requirements(level, "clear")
                if self.tracker_slot is not None:
                    needed = self.tracker_rules[
                        next(
                            address
                            for event, _, address in checks(level)
                            if event == "clear"
                        )
                    ]
                victory.access_rule = lambda state, needed=Counter(
                    needed
                ): state.has_all_counts(needed, self.player)
                victory.place_locked_item(
                    CrashItem(
                        f"{level.name} Defeated",
                        ItemClassification.progression,
                        None,
                        self.player,
                    )
                )
                region.locations.append(victory)
            if (
                self.victory_goal["type"] == "level_clears"
                or "level_clears" in self.victory_goal.get("requirements", {})
            ) and level.key.startswith("L"):
                clear = CrashLocation(
                    self.player, f"{level.name} - Clear Event", None, region
                )
                clear.access_rule = self.location_rule(
                    level, "clear", EVENT_IDS[level.key, "clear"]
                )
                clear.place_locked_item(
                    CrashItem(
                        "Level Cleared",
                        ItemClassification.progression,
                        None,
                        self.player,
                    )
                )
                region.locations.append(clear)

    def extend_hint_information(self, hint_data):
        entrances = {
            destination: source for source, destination in self.level_placements.items()
        }

        def entrance_text(key):
            source = SECRET_SOURCES.get(key, key)
            physical = BY_KEY[entrances[source]]
            area = ("Island", "Floor", "Hub Section")[physical.campaign - 1]
            area = f"{area} {hub_area(physical.key)}"
            if (
                physical.campaign == 3
                and physical.key.startswith("L")
                and int(physical.key[2:]) > 25
            ):
                area = "outside hub section gates"
            text = f"{physical.name} entrance ({area})"
            if source != key:
                text += f" -> {BY_KEY[source].title} secret exit -> {BY_KEY[key].title}"
            return text

        events = [
            (level, event, address)
            for level in self.active_levels
            for event, _, address in checks(level)
        ]
        events.extend(
            (BY_KEY[crate["level"]], crate_event(crate), crate["id"])
            for crate in self.active_crates
        )
        hints = hint_data.setdefault(self.player, {})
        for level, event, address in events:
            if address not in self.active_checks:
                continue
            if (level.key, event) in (
                ("L307", "extra_gem"),
                ("L319", "extra_gem"),
                ("L319", "gem"),
            ) or address in FUTURE_FRENZY_SECRET_CRATES:
                text = f"{level.name} secret entrance (Crash 3 - Secret Warp Room)"
            elif (level.key, event) in SECRET_CHECKS or (
                level.key,
                event,
            ) in SECRET_CRATE_EVENTS:
                source = ALTERNATE_SOURCES[level.key]
                text = f"{entrance_text(source)} -> {BY_KEY[source].title} secret exit -> {level.title}"
            else:
                text = entrance_text(level.key)
                if (level.key, event) == ("L307", "clear"):
                    text += "; also use Hang 'em High secret entrance (Crash 3 - Secret Warp Room)"
            hints[address] = text

    def create_items(self):
        if self.tracker_slot is not None:
            return
        starts = Counter(
            self.lock_requirements(
                f"{BY_KEY[key].name} - Access" for key in self.starting_levels
            )
        )
        starts.update(self.precollected_collectibles.values())
        for name in sorted(starts.elements()):
            self.multiworld.push_precollected(self.create_item(name))
        required = Counter(
            self.lock_requirements(
                f"{level.name} - Access" for level in self.active_levels
            )
        )
        required |= Counter(self.ending_hub)
        if self.shuffle_characters:
            required[CHARACTER_ITEMS[3 - self.starting_character]] = 1
        for level in self.active_levels:
            for event, _, address in checks(level):
                if (
                    address in self.active_checks
                    or self.local_reward_sources.get(address)
                    in self.local_progression_rewards
                ):
                    required |= Counter(self.requirements(level, event))
        for crate in self.active_crates:
            required |= Counter(
                self.box_requirements(BY_KEY[crate["level"]], crate_event(crate))
            )
        required -= starts
        locked = set(self.locked_collectibles.values())
        local_reward_items = set(self.local_reward_sources.values())
        shuffled = set(self.shuffled_collectibles.values()) - set(starts)
        for name in locked | local_reward_items | shuffled:
            required.pop(name, None)
        optional = [
            name
            for name in (*GEMS, *ABILITIES)
            if name not in required
            and name not in starts
            and name not in locked
            and name not in shuffled
            and name not in local_reward_items
            and int(name[6]) in {level.campaign for level in self.active_levels}
        ]
        capacity = len(self.active_checks) - len(self.locked_collectibles)
        progression_count = sum(required.values()) + len(shuffled)
        if progression_count > capacity:
            raise ValueError(
                "Selected randomized checks cannot hold required progression items. "
                "Enable more box checks or select fewer AP locations"
            )
        names = (
            sorted([*required.elements(), *shuffled])
            + optional[: capacity - progression_count]
        )
        pool = [self.create_item(name) for name in names]
        for item in pool:
            if item.name not in required and not (
                item.name in shuffled and item.name in self.local_progression_rewards
            ):
                item.classification = ItemClassification.useful
        tokens = 0
        if self.victory_goal[
            "type"
        ] == "token_hunt" or "token_hunt" in self.victory_goal.get("requirements", {}):
            filler = capacity - len(pool)
            if not filler:
                raise ValueError(
                    "Token Hunt requires at least one filler slot after progression, "
                    "collectible rewards and useful items. Enable more box checks "
                    "or select more randomized checks."
                )
            tokens = (filler * self.options.token_percentage.value + 99) // 100
            target = (tokens * self.options.token_required_percentage.value + 99) // 100
            if self.victory_goal["type"] == "token_hunt":
                self.victory_goal["required"] = target
            else:
                self.victory_goal["requirements"]["token_hunt"] = target
        pool.extend(self.create_item(TOKEN) for _ in range(tokens))
        pool.extend(
            self.create_item(self.get_filler_item_name())
            for _ in range(capacity - len(pool))
        )
        self.multiworld.itempool.extend(pool)

    def cortex_requirements_met(self, state):
        return all(
            state.has(
                TOKEN if kind == "token_hunt" else "Level Cleared", self.player, count
            )
            for kind, count in self.victory_goal.get("requirements", {}).items()
        )

    def ending_requirements_met(self, state):
        return (
            state.has_all_counts(Counter(self.ending_hub), self.player)
            and state.count_from_list_unique(self.ending_rewards, self.player)
            >= (
                GREAT_HALL_GEMS
                if self.ending_campaign == 1
                else len(self.ending_rewards)
            )
            and state.has_all(
                (f"{BY_KEY[key].name} Defeated" for key in self.goal_levels),
                self.player,
            )
            and state.has_all(self.ending_exits.values(), self.player)
        )

    def set_rules(self):
        kind, count = self.victory_goal["type"], self.victory_goal["required"]
        if self.ending_campaign:
            self.multiworld.completion_condition[self.player] = lambda state: (
                self.ending_requirements_met(state)
                and (
                    not self.ending_scene_item
                    or state.has(self.ending_scene_item, self.player)
                )
            )
        elif kind in ("cortex", "all_bosses", "cortex_last", "cortex_requirements"):
            self.multiworld.completion_condition[
                self.player
            ] = lambda state: self.cortex_requirements_met(state) and state.has_all(
                tuple(f"{BY_KEY[key].name} Defeated" for key in self.goal_levels),
                self.player,
            )
        else:
            self.multiworld.completion_condition[self.player] = lambda state: state.has(
                TOKEN if kind == "token_hunt" else "Level Cleared", self.player, count
            )

    def fill_slot_data(self):
        if self.tracker_slot is not None:
            return self.tracker_slot
        result = {
            "protocol": (
                COLLECTIBLE_PROTOCOL
                if self.boss_crystal_locks
                or self.secret_relic_locks
                or self.key_checks
                or self.ending_campaign
                else PROTOCOL
            ),
            "hub_area_locks": self.hub_area_locks,
            "level_access_locks": self.level_access_locks,
            "prototype": True,
            "crate_checks": bool(self.active_crates),
            "starting_levels": self.starting_levels,
            "level_shuffle": self.options.level_shuffle.value,
            "crashsanity": bool(self.options.crashsanity.value),
            "movement_styles": self.movement_styles,
            "death_link": bool(self.options.death_link.value),
            "level_placements": self.level_placements,
            "selected_campaigns": list(self.enabled_campaigns),
            "level_pool": self.available_level_pool,
            "goal_levels": self.goal_levels,
            "victory_goal": self.victory_goal,
            "selected_levels": [level.key for level in self.active_levels],
        }
        if self.starting_character:
            result["protocol"] = CHARACTER_PROTOCOL
            result["starting_character"] = self.starting_character
            result["shuffle_characters"] = self.shuffle_characters
        for name in ("boss_crystal_locks", "secret_relic_locks", "key_checks"):
            if getattr(self, name):
                result[name] = True
        selected_checks = (
            (str(address), CHECK_CATALOGUE[str(address)])
            for address in sorted(self.active_checks)
        )
        routes = {
            address: self.check_routes(BY_KEY[check["level"]], check["event"])
            for address, check in selected_checks
        }
        result["check_requirements"] = {
            address: [ITEMS[name] for name in options[0]]
            for address, options in routes.items()
        }
        result["alternate_check_requirements"] = {
            address: [[ITEMS[name] for name in needed] for needed in options[1:]]
            for address, options in routes.items()
            if len(options) > 1
        }
        result["vanilla_collectibles"] = self.vanilla_collectibles
        result["collectible_locations"] = {
            str(address): {
                "item": ITEMS[name],
                "mode": (
                    "randomized" if address in self.shuffled_collectibles else "vanilla"
                ),
            }
            for address, name in self.selected_collectibles.items()
        }
        result["local_reward_sources"] = {
            str(address): {
                "level": level.key,
                "event": event,
                "item": ITEMS[self.local_reward_sources[address]],
                "requirements": [
                    ITEMS[name] for name in self.check_routes(level, event)[0]
                ],
                "alternate_requirements": [
                    [ITEMS[name] for name in needed]
                    for needed in self.check_routes(level, event)[1:]
                ],
            }
            for level in self.active_levels
            for event, _, address in checks(level)
            if address in self.local_reward_sources
        }
        result["collectible_item_rewards"] = {
            str(ITEMS[name]): str(address)
            for address, name in self.shuffled_collectibles.items()
        }
        result["box_item_spoilers"] = bool(self.options.box_item_spoilers.value)
        return result
