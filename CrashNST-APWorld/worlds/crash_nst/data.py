"""level data, archipelago IDs and item requirements"""

from dataclasses import dataclass
from collections import Counter
import hashlib
import json
from pkgutil import get_data

GAME = "Crash Bandicoot N. Sane Trilogy"
BASE = 0xCB0000
PROTOCOL = 5
COLLECTIBLE_PROTOCOL = 6
CHARACTER_PROTOCOL = 7
COMPACT_PROTOCOL = 8


@dataclass(frozen=True)
class Level:
    key: str
    title: str

    @property
    def campaign(self):
        return int(self.key[1])

    @property
    def name(self):
        return f"Crash {self.campaign} - {self.title}"

    @property
    def number(self):
        # bosses use a separate ID range from regular levels in the same campaign
        return int(self.key[1:]) + (1000 if self.key.startswith("B") else 0)


_LEVELS = """
L101|N. Sanity Beach
L102|Jungle Rollers
L103|The Great Gate
L104|Boulders
L105|Upstream
L106|Rolling Stones
L107|Hog Wild
L108|Native Fortress
L109|Up the Creek
L110|The Lost City
L111|Temple Ruins
L112|Road to Nowhere
L113|Boulder Dash
L114|Whole Hog
L115|Sunset Vista
L116|Heavy Machinery
L117|Cortex Power
L118|Generator Room
L119|Toxic Waste
L120|The High Road
L121|Slippery Climb
L122|Lights Out
L123|Fumbling in the Dark
L124|Jaws of Darkness
L125|Castle Machinery
L126|The Lab
L128|Stormy Ascent
B101|Papu Papu
B102|Ripper Roo
B103|Koala Kong
B104|Pinstripe Potoroo
B105|Dr. Nitrus Brio
B106|Dr. Neo Cortex
L201|Turtle Woods
L202|Snow Go
L203|Hang Eight
L204|The Pits
L205|Crash Dash
L206|Snow Biz
L207|Air Crash
L208|Bear It
L209|Crash Crush
L210|The Eel Deal
L211|Plant Food
L212|Sewer or Later
L213|Bear Down
L214|Road to Ruin
L215|Un-Bearable
L216|Hangin' Out
L217|Diggin' It
L218|Cold Hard Crash
L219|Ruination
L220|Bee-Having
L221|Piston It Away
L222|Rock It
L223|Night Fight
L224|Pack Attack
L225|Spaced Out
L226|Totally Bear
L227|Totally Fly
B201|Ripper Roo
B202|Komodo Brothers
B203|Tiny Tiger
B204|Dr. N. Gin
B205|Dr. Neo Cortex
L301|Toad Village
L302|Under Pressure
L303|Orient Express
L304|Bone Yard
L305|Makin' Waves
L306|Gee Wiz
L307|Hang 'em High
L308|Hog Ride
L309|Tomb Time
L310|Midnight Run
L311|Dino Might!
L312|Deep Trouble
L313|High Time
L314|Road Crash
L315|Double Header
L316|Sphynxinator
L317|Bye Bye Blimps
L318|Tell No Tales
L319|Future Frenzy
L320|Tomb Wader
L321|Gone Tomorrow
L322|Orange Asphalt
L323|Flaming Passion
L324|Mad Bombers
L325|Bug Lite
L326|Ski Crazed
L328|Area 51?
L330|Rings of Power
L331|Hot Coco
L332|Eggipus Rex
L333|Future Tense
B301|Tiny Tiger
B302|Dingodile
B303|N. Tropy
B304|N. Gin
B305|Neo Cortex
"""
LEVELS = tuple(Level(*line.split("|")) for line in _LEVELS.strip().splitlines())
GREAT_HALL = Level("L127", "The Great Hall")
CATALOGUE_LEVELS = (*LEVELS, GREAT_HALL)
BY_KEY = {level.key: level for level in CATALOGUE_LEVELS}
STARTS = ("L101", "L102", "L201", "L202", "L301", "L302")
FINALS = ("B106", "B205", "B305")
CHARACTER_ITEMS = {1: "Crash", 2: "Coco"}
LEVEL_CHARACTERS = {
    **dict.fromkeys(
        (
            "B101",
            "L107",
            "B102",
            "L114",
            "B103",
            "B104",
            "B105",
            "B106",
            "B201",
            "L208",
            "B202",
            "L213",
            "L215",
            "B203",
            "B204",
            "L222",
            "L224",
            "B205",
            "L226",
            "L302",
            "B301",
            "L308",
            "B302",
            "L312",
            "L314",
            "B303",
            "L322",
            "B305",
            "L328",
        ),
        1,
    ),
    **dict.fromkeys(("L303", "L305", "L310", "L318", "B304", "L326", "L331"), 2),
}


def character_requirement(level, starting_character):
    character = LEVEL_CHARACTERS.get(level)
    return (
        CHARACTER_ITEMS[character]
        if starting_character and character and character != starting_character
        else None
    )


# these stages keep their entrances when regular hub levels are shuffled
SECRET_SOURCES = {"L226": "L215", "L227": "L216", "L331": "L314", "L332": "L311"}
# these entrances enter another section of an existing stage, and are never shuffled
ALTERNATE_SOURCES = {"L202": "L207", "L207": "L213", "L214": "L217"}
C2_SECRET_EXIT_SOURCES = tuple(
    source
    for destination, source in {**ALTERNATE_SOURCES, **SECRET_SOURCES}.items()
    if destination.startswith("L2")
)
SECRET_CHECKS = frozenset({("L202", "extra_gem"), ("L207", "gem"), ("L214", "gem")})
C3_RELIC_ENTRANCES = {
    "L326": 5,
    "L307-alternate": 10,
    "L328": 15,
    "L319-alternate": 20,
    "L330": 25,
}
ENDING_TYPES = ("secret_ending_1", "secret_ending_2", "secret_ending_3")
GREAT_HALL_GEMS = 20
COLORS = {
    1: ("Blue", "Green", "Orange", "Purple", "Red", "Yellow"),
    2: ("Blue", "Green", "Purple", "Red", "Yellow"),
    3: ("Blue", "Green", "Purple", "Red", "Yellow"),
}
GEMS = tuple(
    f"Crash {game} - {color} Gem" for game, colors in COLORS.items() for color in colors
)
ABILITIES = (
    "Crash 2 - Speed Shoes",
    "Crash 3 - Super Body Slam",
    "Crash 3 - Double Jump",
    "Crash 3 - Death Tornado Spin",
    "Crash 3 - Fruit Bazooka",
    "Crash 3 - Speed Shoes",
)
ITEMS = {f"{level.name} - Access": BASE + level.number for level in CATALOGUE_LEVELS}
ITEMS.update({name: BASE + 2000 + index for index, name in enumerate(GEMS)})
ITEMS.update({name: BASE + 2100 + index for index, name in enumerate(ABILITIES)})
ITEMS["Nothing"] = BASE + 2200
FILLER = ("1-Up", "Wumpa Fruit")
ITEMS.update({name: BASE + 2201 + index for index, name in enumerate(FILLER)})
TOKEN = "AP Token"
ITEMS[TOKEN] = BASE + 2203
ITEMS.update(
    {name: BASE + 2203 + character for character, name in CHARACTER_ITEMS.items()}
)
HUB_ITEMS = {
    (1, 2): "Crash 1 - Progressive Island Access",
    (2, 2): "Crash 2 - Progressive Elevator Access",
    **{(3, area): f"Crash 3 - Hub Section {area} Unlock" for area in range(2, 6)},
}
ITEMS.update(
    {name: BASE + 2300 + game * 10 + area for (game, area), name in HUB_ITEMS.items()}
)
HUB_ITEM_COUNTS = {HUB_ITEMS[1, 2]: 2, HUB_ITEMS[2, 2]: 4}


def valid_requirement_counts(items):
    return all(
        count <= HUB_ITEM_COUNTS.get(name, 1) for name, count in Counter(items).items()
    )


def hub_area(key):
    """area of a physical entrance. secret stages use their source entrance."""
    key = SECRET_SOURCES.get(key, key)
    game, number = int(key[1]), int(key[2:])
    if game == 1:
        if key[0] == "B":
            return 1 if number == 1 else 2 if number <= 3 else 3
        return 1 + (number >= 9) + (number >= 16)
    if key[0] == "B":
        return number
    # crash 3's bonus/DLC buttons are outside the four electric gates
    if game == 3 and number > 25:
        return 1
    return (number - 1) // 5 + 1


def hub_requirements(key):
    game, area = int(key[1]), hub_area(key)
    if area == 1:
        return ()
    if game != 3:
        return (HUB_ITEMS[game, 2],) * (area - 1)
    return (HUB_ITEMS[game, area],)


def lock_requirements(required, placements, hub_locks, level_locks):
    entrances = {destination: source for source, destination in placements.items()}
    access_levels = {f"{level.name} - Access": level.key for level in CATALOGUE_LEVELS}
    result = Counter()
    for name in required:
        key = access_levels.get(name)
        if key is None:
            result[name] = 1
            continue
        if level_locks:
            result[name] = 1
        if hub_locks:
            parent = SECRET_SOURCES.get(key, key)
            result |= Counter(hub_requirements(entrances.get(parent, parent)))
    return tuple(result.elements())


def validate_level_placements(selected, placements, campaigns, shuffle):
    """destinations are unique. ordinary physical entrances belong to enabled hubs."""
    if (
        type(shuffle) is not int
        or shuffle not in (0, 1, 2)
        or type(placements) is not dict
        or len(placements) != len(selected)
        or any(
            key not in BY_KEY or type(value) is not str or value not in selected
            for key, value in placements.items()
        )
        or set(placements.values()) != set(selected)
    ):
        raise ValueError("Invalid NST tracker level placements")
    for source, destination in placements.items():
        secret = source in SECRET_SOURCES
        if (
            (secret and destination != source)
            or (not secret and BY_KEY[source].campaign not in campaigns)
            or (
                (source.startswith("B") or "L127" in (source, destination))
                and source != destination
            )
            or (source.startswith("L") and not destination.startswith("L"))
            or (shuffle != 2 and source not in selected)
            or (shuffle == 0 and source != destination)
            or (shuffle == 1 and source[1] != destination[1])
        ):
            raise ValueError("Invalid NST tracker entrance or shuffle mode")
    if any(
        key in selected and (source not in selected or placements.get(key) != key)
        for key, source in SECRET_SOURCES.items()
    ):
        raise ValueError(
            "Secret stages need their original source levels and entrances"
        )
    if any(
        key in selected and source not in selected
        for key, source in ALTERNATE_SOURCES.items()
    ):
        raise ValueError("Alternate entrances need their source levels")


def validate_victory_goal(selected, bosses, config):
    """validate the victory condition against the selected pool"""
    if type(config) is dict and config.get("type") == "cortex_requirements":
        if set(config) != {"type", "required", "boss_mode", "requirements"}:
            raise ValueError("Invalid Cortex requirements")
        mode, required = config["boss_mode"], config["requirements"]
        if (
            mode not in ("cortex", "all_bosses", "cortex_last")
            or type(required) is not dict
            or not required
        ):
            raise ValueError("Invalid Cortex requirements")
        validate_victory_goal(
            selected, bosses, {"type": mode, "required": config["required"]}
        )
        for kind, count in required.items():
            if kind not in ("level_clears", "token_hunt"):
                raise ValueError("Unknown Cortex requirement")
            validate_victory_goal(selected, [], {"type": kind, "required": count})
        return {**config, "requirements": dict(required)}
    finals = {key for key in selected if key in FINALS}
    regular = sum(key.startswith("L") for key in selected)
    if (
        type(config) is not dict
        or (
            set(config) != {"type", "required"}
            and not (
                set(config) == {"type", "required", "future_tense"}
                and config["type"] == ENDING_TYPES[2]
                and config["future_tense"] is True
                and "L333" in selected
            )
        )
        or config["type"]
        not in (
            "cortex",
            "all_bosses",
            "cortex_last",
            "level_clears",
            "token_hunt",
            *ENDING_TYPES,
        )
        or type(config["required"]) is not int
        or type(bosses) is not list
        or any(type(key) is not str for key in bosses)
        or len(set(bosses)) != len(bosses)
    ):
        raise ValueError("Invalid victory goal")
    if config["type"] in ENDING_TYPES:
        campaign = ENDING_TYPES.index(config["type"]) + 1
        expected = {1: ["L127"], 2: ["B205"], 3: ["B305"]}
        target = GREAT_HALL_GEMS if campaign == 1 else 0
        if (
            config["required"] != target
            or bosses != expected[campaign]
            or not set(bosses) <= set(selected)
            or (campaign > 1 and not ending_levels(campaign) <= set(selected))
        ):
            raise ValueError(
                "Secret ending requires its original campaign level pool and goal boss"
            )
    elif config["type"] in ("all_bosses", "cortex_last"):
        campaigns = {BY_KEY[key].campaign for key in bosses if key in BY_KEY}
        expected = {
            level.key
            for level in LEVELS
            if level.key.startswith("B") and level.campaign in campaigns
        }
        if (
            config["required"] != 0
            or not bosses
            or set(bosses) != expected
            or not expected <= set(selected)
        ):
            raise ValueError(
                "All-bosses goal requires every boss in its goal campaigns"
            )
    elif config["type"] == "cortex":
        if config["required"] != 0 or not bosses or not set(bosses) <= finals:
            raise ValueError("Cortex goal requires selected final bosses")
    else:
        maximum = regular if config["type"] == "level_clears" else len(LOCATIONS)
        if bosses or not 1 <= config["required"] <= maximum:
            raise ValueError(
                "Goal Count exceeds selected regular levels, or token count is invalid"
            )
    return dict(config)


# separate gem events, in addition to a normal all-boxes gem
# Crash 1 colors replace the normal box gem
C1_COLORS = {
    "L110": "Green",
    "L118": "Orange",
    "L119": "Blue",
    "L121": "Red",
    "L122": "Purple",
    "L126": "Yellow",
}
EXTRA_GEMS = {
    "L201": "Blue Gem",
    "L202": "Red Gem",
    "L203": "Timed Gem",
    "L207": "Death Route Gem",
    "L210": "Green Gem",
    "L211": "Yellow Gem",
    "L212": "Gem Route Gem",
    "L214": "Death Route Gem",
    "L217": "Death Route Gem",
    "L218": "Death Route Gem",
    "L219": "Gem Route Gem",
    "L220": "Purple Gem",
    "L221": "Death Route Gem",
    "L223": "Death Route Gem",
    "L225": "Gem Route Gem",
    "L304": "Gem Route Gem",
    "L307": "Yellow Gem",
    "L309": "Gem Route Gem",
    "L311": "Gem Route Gem",
    "L312": "Red Gem",
    "L313": "Purple Gem",
    "L316": "Gem Route Gem",
    "L319": "Secret Route Gem",
    "L320": "Blue Gem",
    "L321": "Gem Route Gem",
    "L323": "Green Gem",
    "L325": "Gem Route Gem",
    "L328": "Race Gem",
    "L330": "Race Gem",
    "L333": "Death Route Gem",
}

# levels with colored-gem routes
GEM_PATHS = {
    "L102": ("Green",),
    "L103": ("Yellow",),
    "L105": ("Orange",),
    "L106": ("Blue",),
    "L108": ("Red",),
    "L112": ("Red",),
    "L113": ("Purple",),
    "L117": ("Blue",),
    "L122": ("Yellow",),
    "L124": ("Blue",),
    "L125": ("Green",),
    "L203": ("Blue",),
    "L206": ("Red",),
    "L212": ("Yellow",),
    "L219": ("Green",),
    "L225": COLORS[2],
    "L304": ("Red",),
    "L309": ("Purple",),
    "L311": ("Yellow",),
    "L316": ("Blue",),
    "L321": ("Green",),
    "L325": COLORS[3],
}
# route gems and all-box rewards have different prerequisites from ordinary clears.
BOX_GEM_PATHS = {
    key: colors
    for key, colors in GEM_PATHS.items()
    if key.startswith("L1") and key != "L125"
}
BOX_GEM_PATHS.update(
    {key: GEM_PATHS[key] for key in ("L203", "L206", "L309", "L311", "L321")}
)
EXTRA_GEM_PATHS = {
    key: GEM_PATHS[key]
    for key in ("L212", "L219", "L225", "L304", "L309", "L311", "L316", "L321", "L325")
}
CRYSTAL_LEVELS = frozenset(
    f"L{game}{index:02}" for game in (2, 3) for index in range(1, 26)
)


def check_category(level, event):
    if event == "crystal":
        return "crystal"
    if event == "relic":
        return "relic"
    if event == "gem" and level.key in C1_COLORS:
        return "colored_gem"
    if event == "extra_gem" and EXTRA_GEMS[level.key] in {
        f"{color} Gem" for colors in COLORS.values() for color in colors
    }:
        return "colored_gem"
    if event in ("gem", "extra_gem"):
        return "white_gem"
    return "clear"


def checks(level):
    """(event key, display name, stable location ID)."""
    address = BASE + 10000 + level.number * 10
    yield "clear", f"{level.name} - Clear", address
    if level.key.startswith("B") or level.key == "L127":
        return
    if level.key in ("L115", "L124"):
        yield "key", f"{level.name} - Key", address + 5
    label = "Gem" if level.key == "L332" else "Box Gem"
    if level.key in C1_COLORS:
        label = f"{C1_COLORS[level.key]} Gem (All Boxes, No Death)"
    yield "gem", f"{level.name} - {label}", address + 1
    if level.key in EXTRA_GEMS:
        yield "extra_gem", f"{level.name} - {EXTRA_GEMS[level.key]}", address + 2
    yield "relic", f"{level.name} - Relic (Any Tier)", address + 3
    if level.key in CRYSTAL_LEVELS:
        yield "crystal", f"{level.name} - Power Crystal", address + 4


LOCATIONS = {
    name: address for level in CATALOGUE_LEVELS for _, name, address in checks(level)
}
EVENT_IDS = {
    (level.key, event): address
    for level in CATALOGUE_LEVELS
    for event, _, address in checks(level)
}
# colored gems reuse their route-unlock item
VANILLA_REWARDS = {
    address: (
        (
            f"Crash {level.campaign} - {C1_COLORS[level.key]} Gem"
            if level.key in C1_COLORS
            else f"Crash {level.campaign} - {EXTRA_GEMS[level.key]}"
        )
        if check_category(level, event) == "colored_gem"
        else name
    )
    for level in LEVELS
    for event, name, address in checks(level)
    if event not in ("clear", "key")
}
VANILLA_ITEMS = {
    name: address - 7000
    for address, name in VANILLA_REWARDS.items()
    if name not in GEMS
}
ITEMS.update(VANILLA_ITEMS)


def ending_levels(campaign):
    return {
        level.key
        for level in LEVELS
        if level.key.startswith(f"L{campaign}") and level.key != "L333"
    }


def collectible_names(campaign, events, selected):
    return frozenset(
        VANILLA_REWARDS[address]
        for (level, event), address in EVENT_IDS.items()
        if level in selected and int(level[1]) == campaign and event in events
    )


def ending_reward_groups(campaign, selected, future_tense=False):
    eligible = selected if campaign == 1 or future_tense else ending_levels(campaign)
    gems = collectible_names(campaign, ("gem", "extra_gem"), eligible)
    if campaign == 1:
        return ((gems, GREAT_HALL_GEMS),)
    crystals = collectible_names(campaign, ("crystal",), eligible)
    if campaign == 2:
        return (gems, len(gems)), (crystals, len(crystals))
    relics = collectible_names(campaign, ("relic",), eligible)
    return (gems, 44), (crystals, 25), (relics, 30)


def collectible_gate(level, event, boss_crystals, secret_relics):
    if boss_crystals and level[0] == "B" and level[1] in "23":
        return int(level[1]), "crystal", int(level[3]) * 5
    if secret_relics:
        if (level, event) in (
            ("L307", "extra_gem"),
            ("L319", "gem"),
            ("L319", "extra_gem"),
        ):
            level += "-alternate"
        if level in C3_RELIC_ENTRANCES:
            return 3, "relic", C3_RELIC_ENTRANCES[level]
    return None


CRATES = json.loads(get_data(__name__, "crates.json"))


def crate_event(crate):
    if crate.get("map_member"):
        return "box:" + crate["name"] + "@map:" + crate["map_stage"]
    if crate.get("bonus_member"):
        return "box:" + crate["name"] + "@bonus:" + crate["bonus_stage"]
    return "box:" + crate["name"] + ("@gem_route" if crate.get("route_member") else "")


def crate_location(crate):
    name = f"{BY_KEY[crate['level']].name} - Box {crate['name']}"
    if crate.get("map_member"):
        route = "Death Route" if crate["map_stage"] == "Death" else "Main Map"
        return f"{name} [{route}]"
    if crate.get("bonus_member"):
        return f"{name} [Bonus: {crate['bonus_stage']}]"
    return name + (" [Gem Route]" if crate.get("route_member") else "")


for crate in CRATES:
    LOCATIONS[crate_location(crate)] = crate["id"]

CHECK_CATALOGUE = {
    **{
        str(address): {"level": key, "event": event}
        for (key, event), address in EVENT_IDS.items()
    },
    **{
        str(crate["id"]): {"level": crate["level"], "event": crate_event(crate)}
        for crate in CRATES
    },
}


def pack_check_groups(routes_by_address):
    groups = {}
    for address, routes in routes_by_address.items():
        groups.setdefault(tuple(map(tuple, routes)), []).append(address)
    return [
        [list(map(list, routes)), addresses] for routes, addresses in groups.items()
    ]


def _unpack_check_groups(groups):
    if type(groups) is not list or len(groups) > len(CHECK_CATALOGUE):
        raise ValueError("Invalid NST check groups")
    by_address = {}
    for group in groups:
        if type(group) is not list or len(group) != 2:
            raise ValueError("Invalid NST check group")
        routes, addresses = group
        if (
            type(routes) is not list
            or not 1 <= len(routes) <= 3
            or any(
                type(route) is not list
                or len(route) > 40
                or any(type(item) is not int for item in route)
                for route in routes
            )
            or type(addresses) is not list
            or not 1 <= len(addresses) <= len(CHECK_CATALOGUE)
        ):
            raise ValueError("Invalid NST check group")
        for address in addresses:
            key = str(address)
            if (
                type(address) is not int
                or key not in CHECK_CATALOGUE
                or key in by_address
            ):
                raise ValueError("Unknown or duplicate NST check ID")
            by_address[key] = routes
    return by_address


def expand_slot_data(slot):
    if slot.get("protocol") != COMPACT_PROTOCOL:
        return slot
    placements = slot.get("level_placements")
    if (
        type(placements) is not dict
        or not 1 <= len(placements) <= len(BY_KEY)
        or any(type(key) is not str or key not in BY_KEY for key in placements.values())
        or len(set(placements.values())) != len(placements)
    ):
        raise ValueError("Invalid NST compact level placements")
    selected = set(placements.values())
    checks_by_id = _unpack_check_groups(slot.get("check_groups"))
    local_by_id = _unpack_check_groups(slot.get("local_reward_groups"))
    vanilla = slot.get("vanilla_reward_ids")
    if (
        type(vanilla) is not list
        or len(vanilla) > len(VANILLA_REWARDS)
        or any(type(address) is not int for address in vanilla)
    ):
        raise ValueError("Invalid NST vanilla reward IDs")
    expected = {
        str(address): ITEMS[name]
        for address, name in VANILLA_REWARDS.items()
        if CHECK_CATALOGUE[str(address)]["level"] in selected
    }
    checked_rewards = expected.keys() & checks_by_id.keys()
    vanilla_ids = {str(address) for address in vanilla}
    if (
        len(vanilla_ids) != len(vanilla)
        or vanilla_ids - checked_rewards
        or local_by_id.keys() != expected.keys() - checked_rewards
    ):
        raise ValueError("Invalid NST compact collectible sources")
    return {
        **{
            key: value
            for key, value in slot.items()
            if key not in ("check_groups", "local_reward_groups", "vanilla_reward_ids")
        },
        "protocol": (
            CHARACTER_PROTOCOL
            if "starting_character" in slot or "shuffle_characters" in slot
            else COLLECTIBLE_PROTOCOL
        ),
        "selected_levels": [
            level.key for level in CATALOGUE_LEVELS if level.key in selected
        ],
        "check_requirements": {
            address: routes[0] for address, routes in checks_by_id.items()
        },
        "alternate_check_requirements": {
            address: routes[1:]
            for address, routes in checks_by_id.items()
            if len(routes) > 1
        },
        "collectible_locations": {
            address: {
                "item": expected[address],
                "mode": "vanilla" if address in vanilla_ids else "randomized",
            }
            for address in checked_rewards
        },
        "local_reward_sources": {
            address: {
                **CHECK_CATALOGUE[address],
                "item": expected[address],
                "requirements": routes[0],
                "alternate_requirements": routes[1:],
            }
            for address, routes in local_by_id.items()
        },
    }


def slot_checks(slot):
    slot = expand_slot_data(slot)
    rules = slot.get("check_requirements")
    if (
        not isinstance(rules, dict)
        or not rules
        or rules.keys() - CHECK_CATALOGUE.keys()
    ):
        raise ValueError("Invalid NST check IDs")
    return {address: CHECK_CATALOGUE[address] for address in rules}


CRATE_GEM_REQUIREMENTS = {
    (crate["level"], crate_event(crate)): tuple(crate["gem_requirements"])
    for crate in CRATES
    if "gem_requirements" in crate
}
# the nine Nitros in this section can also be destroyed by the main-route detonator
FUTURE_FRENZY_SECRET_CRATES = frozenset(
    (
        *range(13730486, 13730509),
        13730531,
        *range(13730576, 13730586),
        *range(13730595, 13730598),
    )
)
_FUTURE_FRENZY_SECRET_EVENTS = {
    crate_event(crate) for crate in CRATES if crate["id"] in FUTURE_FRENZY_SECRET_CRATES
}
SUPER_BODY_SLAM, DOUBLE_JUMP = ABILITIES[1:3]
DEATH_TORNADO_SPIN, FRUIT_BAZOOKA = ABILITIES[3:5]
_TOMB_WADER_BONUS_EXPLOSIVES = (*range(13731587, 13731591), 13731601)

# stable crate IDs distinguish the tested groups even when two routes share crate names
_C3_CRATE_POWER_GROUPS = (
    # Future Frenzy's remaining secret-entrance and bonus crates
    (
        (
            *range(13730487, 13730506),
            13730507,
            *range(13730509, 13730528),
            13730531,
            *range(13730577, 13730580),
            *range(13730581, 13730586),
            13730597,
        ),
        (DOUBLE_JUMP,),
    ),
    # Tomb Wader's four Nitros and TNT can be reached with either power
    (_TOMB_WADER_BONUS_EXPLOSIVES, (DOUBLE_JUMP,)),
    # Gone Tomorrow's far bonus groups can also be shot
    (
        (13732565, 13732566, *range(13732569, 13732576), 13732579, 13732580),
        (FRUIT_BAZOOKA,),
    ),
    # Flaming Passion's Bazooka-only crates and the later bonus crates that require Double Jump
    ((13734596, 13734597, 13734605, 13734628), (FRUIT_BAZOOKA,)),
    (
        (
            *range(13734581, 13734593),
            *range(13734598, 13734605),
            *range(13734606, 13734609),
        ),
        (DOUBLE_JUMP, FRUIT_BAZOOKA),
    ),
    # Future Tense's upper path needs the Bazooka switch before the Death Route
    (
        (13744818, 13744819, 13744846, 13744860, 13744881, 13744887, 13744888),
        (FRUIT_BAZOOKA,),
    ),
    ((13744851,), (DOUBLE_JUMP, FRUIT_BAZOOKA)),
)
_C3_CRATE_POWERS_BY_ID = {
    address: powers
    for addresses, powers in _C3_CRATE_POWER_GROUPS
    for address in addresses
}
C3_CRATE_POWER_REQUIREMENTS = {
    (crate["level"], crate_event(crate)): (
        (DOUBLE_JUMP, FRUIT_BAZOOKA)
        if crate.get("map_stage") == "Death"
        else _C3_CRATE_POWERS_BY_ID[crate["id"]]
    )
    for crate in CRATES
    if crate["id"] in _C3_CRATE_POWERS_BY_ID
    or (crate["level"] == "L333" and crate.get("map_stage") == "Death")
}
C3_GEM_POWER_REQUIREMENTS = {
    ("L311", "gem"): (SUPER_BODY_SLAM,),
    ("L319", "gem"): (DOUBLE_JUMP,),
    ("L319", "extra_gem"): (DOUBLE_JUMP,),
    ("L320", "gem"): (DOUBLE_JUMP,),
    ("L321", "gem"): (FRUIT_BAZOOKA,),
    ("L323", "gem"): (DOUBLE_JUMP, FRUIT_BAZOOKA),
    ("L333", "gem"): (DOUBLE_JUMP, FRUIT_BAZOOKA),
    ("L333", "extra_gem"): (DOUBLE_JUMP, FRUIT_BAZOOKA),
}
_C3_ALTERNATE_POWER_GROUPS = (
    # Future Frenzy crates that can be shot from the secret entrance without jumping
    (
        (13730487, 13730488, 13730489, 13730490, 13730577, 13730578, 13730579),
        (FRUIT_BAZOOKA,),
    ),
    (_TOMB_WADER_BONUS_EXPLOSIVES, (FRUIT_BAZOOKA,)),
    # Gone Tomorrow's bonus can be traversed with jumps for individual Boxsanity checks
    (range(13732569, 13732576), (DOUBLE_JUMP,)),
    ((13732565, 13732566, 13732579, 13732580), (DOUBLE_JUMP, DEATH_TORNADO_SPIN)),
)
_C3_ALTERNATE_POWERS_BY_ID = {
    address: powers
    for addresses, powers in _C3_ALTERNATE_POWER_GROUPS
    for address in addresses
}
C3_ALTERNATE_POWER_REQUIREMENTS = {
    ("L320", "gem"): (FRUIT_BAZOOKA,),
    **{
        (crate["level"], crate_event(crate)): _C3_ALTERNATE_POWERS_BY_ID[crate["id"]]
        for crate in CRATES
        if crate["id"] in _C3_ALTERNATE_POWERS_BY_ID
    },
}
# Air Crash's secret entrance holds the detonator for every Nitro in the level
SECRET_CRATE_EVENTS = frozenset(
    (crate["level"], crate_event(crate))
    for crate in CRATES
    if crate.get("secret_source")
    or (crate["level"] == "L207" and "Nitro" in crate["name"])
)


def requirements(level, event, starting_character=0, *, alternate_powers=False):
    """return required items"""
    required = [f"{level.name} - Access"]
    character = character_requirement(level.key, starting_character)
    if character:
        required.append(character)
    if (level.key, event) == ("L307", "extra_gem"):
        return tuple(required)
    if (level.key, event) in SECRET_CHECKS or (level.key, event) in SECRET_CRATE_EVENTS:
        required.extend(
            requirements(
                BY_KEY[ALTERNATE_SOURCES[level.key]], "clear", starting_character
            )
        )
    if level.key in SECRET_SOURCES:
        required.extend(
            requirements(BY_KEY[SECRET_SOURCES[level.key]], "clear", starting_character)
        )
        if level.key == "L332":
            required.append("Crash 3 - Yellow Gem")
    if event.startswith("box:"):
        colors = GEM_PATHS.get(level.key, ())
    elif event == "gem":
        colors = BOX_GEM_PATHS.get(level.key, ())
    elif event == "extra_gem":
        colors = EXTRA_GEM_PATHS.get(level.key, ())
    else:
        colors = ()
    # a verified crate rule overrides the level-wide estimate, even when it is empty.
    colors = CRATE_GEM_REQUIREMENTS.get((level.key, event), colors)
    required.extend(f"Crash {level.campaign} - {color} Gem" for color in colors)
    check = level.key, event
    if alternate_powers:
        required.extend(C3_ALTERNATE_POWER_REQUIREMENTS[check])
    else:
        required.extend(C3_CRATE_POWER_REQUIREMENTS.get(check, ()))
        required.extend(C3_GEM_POWER_REQUIREMENTS.get(check, ()))
    return tuple(dict.fromkeys(required))


def box_requirements(level, event="box:"):
    return requirements(level, event)


def entrance_requirements(level, active_levels):
    return (
        (f"{level.name} - Access",)
        if level.key in FINALS
        else requirements(level, "clear")
    )


def check_requirements(level, event, active_levels):
    needed = requirements(level, event)
    return tuple(dict.fromkeys((*entrance_requirements(level, active_levels), *needed)))


def entry_routes(level, placements, hub_locks, level_locks, starting_character=0):
    routes = [
        lock_requirements(
            requirements(level, "clear", starting_character),
            placements,
            hub_locks,
            level_locks,
        )
    ]
    if level.key in ALTERNATE_SOURCES:
        for source in entry_routes(
            BY_KEY[ALTERNATE_SOURCES[level.key]],
            placements,
            hub_locks,
            level_locks,
            starting_character,
        ):
            needed = Counter(source)
            if level_locks:
                needed[f"{level.name} - Access"] = 1
            character = character_requirement(level.key, starting_character)
            if character:
                needed[character] = 1
            routes.append(tuple(needed.elements()))
    return tuple(dict.fromkeys(routes))


def check_routes(
    level, event, placements, hub_locks, level_locks, starting_character=0
):
    check = level.key, event
    needed = requirements(level, event, starting_character)
    power_routes = [needed]
    if check in C3_ALTERNATE_POWER_REQUIREMENTS:
        power_routes.append(
            requirements(level, event, starting_character, alternate_powers=True)
        )
    hang_clear = check == ("L307", "clear")
    frenzy_box = level.key == "L319" and (event == "gem" or event.startswith("box:"))
    if frenzy_box:
        secret_routes = tuple(
            tuple(
                name for name in route if level_locks or not name.endswith(" - Access")
            )
            for route in power_routes
        )
        if event == "gem" or event in _FUTURE_FRENZY_SECRET_EVENTS:
            return secret_routes
        # the secret path joins the regular route after the Double Jump section
        secret_route = secret_routes[0]
        normal = lock_requirements(needed, placements, hub_locks, level_locks)
        if normal == secret_route:
            return (normal,)
        return normal, tuple(dict.fromkeys((*secret_route, DOUBLE_JUMP)))
    if hang_clear or check in (
        ("L307", "extra_gem"),
        ("L319", "extra_gem"),
    ):
        # fixed secret-room entrances are outside the hub gates, independent of shuffled main entrances.
        secret_route = tuple(
            name for name in needed if level_locks or not name.endswith(" - Access")
        )
        if not hang_clear:
            return (secret_route,)
        # button 27 joins the route after the main-path checks
        normal_route = lock_requirements(
            needed,
            placements,
            hub_locks,
            level_locks,
        )
        return tuple(dict.fromkeys((normal_route, secret_route)))
    normal_routes = tuple(
        lock_requirements(route, placements, hub_locks, level_locks)
        for route in power_routes
    )
    secret = (level.key, event) in SECRET_CHECKS or (
        level.key,
        event,
    ) in SECRET_CRATE_EVENTS
    # Snow Go's alternate entrance joins late: it reaches the crystal/exit, not its full main-path box run or clock
    alternate = level.key in ALTERNATE_SOURCES and (
        secret
        or event in ("clear", "crystal")
        or (level.key != "L202" and event != "relic")
    )
    if not alternate:
        return normal_routes
    routes = [] if secret else list(normal_routes)
    extras = [name for name in needed if not name.endswith(" - Access")]
    for entry in entry_routes(
        BY_KEY[ALTERNATE_SOURCES[level.key]],
        placements,
        hub_locks,
        level_locks,
        starting_character,
    ):
        needed = Counter(entry)
        needed |= Counter(extras)
        if level_locks:
            needed[f"{level.name} - Access"] = 1
        routes.append(tuple(needed.elements()))
    return tuple(dict.fromkeys(routes))


def level_pools(value):
    """Resolve level names or keys and return each campaign's pool in catalogue order."""
    if type(value) is not dict or set(value) - {"crash_1", "crash_2", "crash_3"}:
        raise ValueError(
            "level_pool must be a dictionary with crash_1/crash_2/crash_3 keys"
        )
    result = {}
    for campaign, names in value.items():
        game = int(campaign[-1])
        if type(names) is not list:
            raise ValueError(f"level_pool.{campaign} must be a list of levels")
        levels = [level for level in LEVELS if level.campaign == game]
        aliases = {
            alias.casefold(): level.key
            for level in levels
            for alias in (level.key, level.title, level.name)
        }
        keys = set()
        for name in names:
            key = (
                aliases.get(name.strip().casefold()) if isinstance(name, str) else None
            )
            if key is None:
                raise ValueError(f"Unknown level in level_pool.{campaign}: {name!r}")
            if key in keys:
                raise ValueError(f"Duplicate level in level_pool.{campaign}: {name!r}")
            keys.add(key)
        result[game] = [level for level in levels if level.key in keys]
    return result


def select_crates(stable_ids, percentage, seed):
    """Select a repeatable percentage of boxes, rounding the count up."""
    if type(percentage) is not int or not 0 <= percentage <= 100:
        raise ValueError("percentage must be an integer from 0 through 100")
    ids = list(stable_ids)
    if any(not isinstance(key, str) or not key or len(key) > 512 for key in ids):
        raise ValueError("Crate IDs must be nonempty strings of at most 512 characters")
    if len(set(ids)) != len(ids):
        raise ValueError("Duplicate crate identities")
    ranked = sorted(
        ids, key=lambda key: (hashlib.sha256(f"{seed}\0{key}".encode()).digest(), key)
    )
    return sorted(ranked[: (len(ids) * percentage + 99) // 100])


# disabled map leftovers: only the root object list references these five crates
INACTIVE_CRATE_IDS = frozenset((13717209, 13717210, 13717211, 13731535, 13731568))


def breakable_crate(crate):
    # excluding unbreakables, switches, debug and inactive objects
    name = crate["name"]
    return (
        crate.get("id") not in INACTIVE_CRATE_IDS
        and "DEBUG" not in name.upper()
        and not name.startswith("Crate_Switch_Nitro")
        and not ("Iron" in name and "IronBound" not in name)
    )
