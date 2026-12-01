"""player options"""

from dataclasses import dataclass

from Options import (
    Choice,
    DefaultOnToggle,
    OptionDict,
    OptionSet,
    PerGameCommonOptions,
    Range,
    Toggle,
    DeathLink,
)
from .data import LEVELS


class HubAreaLocks(Toggle):
    """Require AP area-unlock items for later islands, elevator floors and gated hub sections.

    Crash 1 has Progressive Island Access items,
    Crash 2 has Progressive Elevator Access items
    Crash 3 sections has Hub Section X Unlock items.
    """

    display_name = "Hub Area Locks"


class LevelAccessLocks(DefaultOnToggle):
    """Require each selected level's Access item. Independent of Hub Area Locks.

    When disabled, selected levels only require their hub area and secret-route requirements.
    """

    display_name = "Level Access Locks"


class BossCrystalLocks(Toggle):
    """Require 5 through 25 owned crystals from the boss's campaign for Crash 2 and Crash 3 bosses."""

    display_name = "Boss Crystal Locks"


class SecretRelicLocks(Toggle):
    """Require 5 through 25 owned Crash 3 relics for the five original Secret Warp Room entrances."""

    display_name = "Secret Warp Room Relic Locks"


class KeyChecks(Toggle):
    """Send a check for picking up the key in Sunset Vista / Jaws of Darkness."""

    display_name = "Crash 1 Key Checks"


class ActiveHubs(Choice):
    """Choose which games' hubs and bosses are used. Does not filter the level pool."""

    display_name = "Active Hubs"
    option_all = 0
    option_crash_1 = 1
    option_crash_2 = 2
    option_crash_3 = 3
    option_crash_1_2 = 4
    option_crash_1_3 = 5
    option_crash_2_3 = 6
    default = option_all


class LevelCount(Range):
    """Total regular levels to draw from Level Pool, including secret stages.

    Limited by the pool and available hub entrances. Bosses are added separately.
    """

    display_name = "Level Count"
    range_start = 1
    range_end = 85
    default = 85


class StartingLevels(Range):
    """Number of starting level entrances per active hub.

    Fills the earliest hub areas available among the selected entrances first,
    then unlocks more if needed.
    """

    display_name = "Starting Levels per Hub"
    range_start = 1
    range_end = 31
    default = 2


class Goal(Choice):
    """Choose what the player must complete to win.

    All Cortex requires defeating Cortex in every active hub game.
    Single-Cortex goals require that game's hub to be active.
    Cortex entrances follow the chosen hub area and level access locks.

    Level clears count distinct regular levels from the selected destination pool.

    Token hunt replaces a percentage of filler items with AP Tokens.
    Collecting the required percentage of those tokens wins.

    Secret ending goals require starting that campaign's secret ending cutscene.
    Crash 1 requires 20 gems and The Great Hall's secret exit.
    Crash 2 requires 25 crystals, 42 gems, beating Cortex, and all five secret exits.
    Crash 3 requires 25 crystals, 44 gems, 30 relics of any grade, and beating Cortex.

    Crash 2 and 3 require the complete original level pool, Crash 1 needs 20 Crash 1 levels with white gems.
    """

    display_name = "Goal"
    option_all_cortex = 0
    option_cortex_1 = 1
    option_cortex_2 = 2
    option_cortex_3 = 3
    option_level_clears = 4
    option_token_hunt = 5
    option_secret_ending_1 = 6
    option_secret_ending_2 = 7
    option_secret_ending_3 = 8
    default = option_all_cortex


class RequireAllBosses(Choice):
    """Require every boss, including Cortex, in the campaigns targeted by the goal.

    Applies only to Cortex goals. Required bosses are included even if omitted
    from the level pool. Level-clear and token-hunt goals are unaffected.
    Cortex Last also locks each goal campaign's Cortex until its other bosses are defeated.
    """

    display_name = "Require All Goal Campaign Bosses"
    option_false = 0
    option_true = 1
    option_cortex_last = 2
    alias_off = 0
    alias_no = 0
    alias_on = 1
    alias_yes = 1
    default = option_false


class CortexRequirements(OptionSet):
    """Extra requirements before the goal's Cortex entrances unlock.

    Select level_clears, token_hunt, or both. Every selected requirement must
    be met, then defeat the goal bosses to win. Used only with Cortex goals.
    """

    display_name = "Cortex Unlock Requirements"
    valid_keys = {"level_clears", "token_hunt"}
    default = frozenset()


class GoalCount(Range):
    """Number of distinct levels to clear, including secret stages and excluding bosses.

    Applies to the Level Clears goal or when Level Clears is selected under Cortex Unlock Requirements.
    """

    display_name = "Goal Count"
    range_start = 1
    range_end = LevelCount.range_end
    default = 10


class TokenPercentage(Range):
    """Percentage of filler slots replaced with AP Tokens for token hunt or a Cortex requirement."""

    display_name = "Token Hunt Filler Percentage"
    range_start = 1
    range_end = 100
    default = 20


class TokenRequiredPercentage(Range):
    """Percentage of the available AP Tokens required to win or unlock the goal Cortex bosses."""

    display_name = "Token Hunt Required Percentage"
    range_start = 1
    range_end = 100
    default = 80


class WhiteGemChecks(Range):
    """Percentage of eligible white-gem checks in selected levels."""

    display_name = "White Gem Checks Percent"
    range_start = 0
    range_end = 100
    default = 100


class ColoredGemChecks(Range):
    """Percentage of eligible colored-gem checks in selected levels."""

    display_name = "Colored Gem Checks Percent"
    range_start = 0
    range_end = 100
    default = 100


class CrystalChecks(Range):
    """Percentage of eligible power-crystal checks in selected levels."""

    display_name = "Power Crystal Checks Percent"
    range_start = 0
    range_end = 100
    default = 100


class RelicChecks(Range):
    """Percentage of eligible relic checks in selected levels."""

    display_name = "Relic Checks Percent"
    range_start = 0
    range_end = 100
    default = 100


class LevelShuffle(Choice):
    """Shuffle regular level destinations. Bosses and secret stages keep their entrances.

    Across Campaigns can place any pool level in any active hub.
    Off and Within Campaign use only levels belonging to the active hubs.
    Secret stages keep their vanilla paths and need their source levels in the pool.
    """

    display_name = "Level Placement Shuffle"
    option_off = 0
    option_within_campaign = 1
    option_across_campaigns = 2
    default = option_off


class Boxsanity(Range):
    """Percentage of eligible breakable boxes in selected levels that become AP checks."""

    display_name = "Boxsanity Percent"
    range_start = 0
    range_end = 100
    default = 0


class Crashsanity(Toggle):
    """Experimental: assign Crash 1/2/3 basic movement rules per regular level.

    F10 restores vanilla controls if a style prevents progress."""

    display_name = "Crashsanity"


class CollectibleRewards(OptionDict):
    """Reward modes for power_crystals, white_gems, colored_gems and relics (ankhs).

    randomized (default): shuffle selected rewards.
    vanilla: selected checks keep their original local rewards.
    precollected: shuffle selected rewards and grant unselected collectibles at startup.
    """

    display_name = "Collectible Rewards"
    valid_keys = ("power_crystals", "white_gems", "colored_gems", "relics")
    default = dict.fromkeys(valid_keys, "randomized")

    def modes(self):
        if not isinstance(self.value, dict) or any(
            key not in self.valid_keys
            or value not in ("randomized", "vanilla", "precollected")
            for key, value in self.value.items()
        ):
            raise ValueError(
                f"{self.display_name} accepts power_crystals, white_gems, colored_gems "
                "and relics. Each value must be randomized, vanilla or precollected."
            )
        return {key: self.value.get(key, "randomized") for key in self.valid_keys}

    def verify(self, world, player_name, plando_options):
        super().verify(world, player_name, plando_options)
        self.modes()


class BoxItemSpoilers(Toggle):
    """Color selected, reachable AP boxes by their item classification."""

    display_name = "Box Item Classification Spoilers"


class LevelPool(OptionDict):
    """Allowed levels, grouped under crash_1, crash_2 and crash_3.

    Remove unwanted levels. An empty list or omitted game excludes its levels.
    Use titles, full names or level keys.
    Secret routes also need their source levels in the pool.
    """

    display_name = "Available Level Pool"
    valid_keys = ("crash_1", "crash_2", "crash_3")
    default = {
        f"crash_{game}": [level.title for level in LEVELS if level.campaign == game]
        for game in range(1, 4)
    }

    def verify(self, world, player_name, plando_options):
        super().verify(world, player_name, plando_options)
        from .data import level_pools

        level_pools(self.value)


class StartingCharacter(Choice):
    """Choose how the game selects your starting character.
    Crash or Coco makes both available unless character shuffle is enabled."""

    display_name = "Starting Character"
    option_vanilla = 0
    option_crash = 1
    option_coco = 2
    default = option_vanilla


class ShuffleCharacters(Toggle):
    """Start with one character and find the other as an Archipelago item.
    Levels that require the missing character are locked.
    Vanilla starts as Crash in this mode."""

    display_name = "Shuffle Characters"


@dataclass
class CrashOptions(PerGameCommonOptions):
    active_hubs: ActiveHubs
    hub_area_locks: HubAreaLocks
    level_access_locks: LevelAccessLocks
    boss_crystal_locks: BossCrystalLocks
    secret_relic_locks: SecretRelicLocks
    key_checks: KeyChecks
    goal: Goal
    require_all_bosses: RequireAllBosses
    cortex_requirements: CortexRequirements
    goal_count: GoalCount
    token_percentage: TokenPercentage
    token_required_percentage: TokenRequiredPercentage
    level_pool: LevelPool
    level_count: LevelCount
    starting_levels: StartingLevels
    starting_character: StartingCharacter
    shuffle_characters: ShuffleCharacters
    white_gem_checks: WhiteGemChecks
    colored_gem_checks: ColoredGemChecks
    crystal_checks: CrystalChecks
    relic_checks: RelicChecks
    level_shuffle: LevelShuffle
    boxsanity: Boxsanity
    collectible_rewards: CollectibleRewards
    box_item_spoilers: BoxItemSpoilers
    crashsanity: Crashsanity
    death_link: DeathLink
