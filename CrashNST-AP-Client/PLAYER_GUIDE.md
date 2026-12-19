# Crash N. Sane Trilogy — Archipelago

## Play and configure

| Input | Action |
|---|---|
| F1 / Esc | Open / close the AP console |
| Tab | Complete commands, `!hint` item names and `!hint_location` location names |
| Page Up / Page Down, mouse wheel | Scroll console history |
| F2 | Open / close unlocked entrances and campaign inventory. 1/2/3 or Tab switches hub campaign |
| F7 | Toggle AP markers, labels and HUD |
| F10 | Restore normal movement if you're stuck in Crashsanity |

Console input supports Left/Right, Home/End, Shift selection and Ctrl+A/C/V.
The AP console hides the server address and masks `/server` and `/port` input by default.  
Use `/privacy on` or `/privacy off` to change it for this and future sessions.  
`/status server` reveals the address above the console log until you close the console.  
Automatic connection attempts stop after five failures.  
Correct the connection settings and use `/connect` to start a fresh attempt.

The HUD and F2 tracker show **`checked/in logic (total)`**.  
`C`, `G` and `R` show selected crystal, gem and relic checks, in that order.  
Level counts also show `B` for selected Boxsanity checks and `E` for the level exit check.  
  
`/hubdistance` shows the current and default label distances for all three hubs.  
Use`/hubdistance_c1`, `/hubdistance_c2` or `/hubdistance_c3` to see one hub's values.    
The defaults are 110 in Crash 1, 600 in Crash 2, and 85 in Crash 3.  
`/hubdistance 500` sets all three hubs to 500.  
Settings are saved locally and restored next time.

`/hubscale` shows the current size. Use `/hubscale 150` to enlarge panels and text in all three hubs.  
Choose 50–200 percent (default 100).

Useful local commands:

```text
/help
/status
/boxmarkers tint/bounds/off
/tint_opacity 0.5
/hubdistance 500
/hubdistance_c1 110
/hubdistance_c2 600
/hubdistance_c3 85
/hubscale 150
/outoflogic on/off
/skip_cutscenes on/off
/deathlink_amnesty 5
/disconnect
/connect
```

Markers normally show unchecked selected crates that are in logic: `/outoflogic on` also shows out-of-logic crates.   
`/tint_opacity` shows the current tint strength: Set it from 0 (no tint) to 1 (full tint). The default is 0.75.    
`/skip_cutscenes on` skips the floating-head scenes in the Crash 2 and Crash 3 hubs. Off by default.  
`/deathlink_amnesty X` skips X local deaths before sending the next DeathLink.        
`box_item_spoilers` in the yaml can color markers by item category.  
Chat and `!` commands go to the AP server.

When item spoilers are enabled, the client scouts selected locations on connection without creating hints. Item flags are cached per seed and slot for offline play. Boxes use the normal marker color until their flags arrive.

Press **F2** for unlocked entrances and the owned crystals, gems, relics, colored gems and powers for each campaign.

## World options

- `active_hubs`: which games' hubs and bosses are used. Choose `all`, `crash_1`, `crash_2`, `crash_3`, `crash_1_2`, `crash_1_3` or `crash_2_3`.
- `level_count`: total regular levels to draw from the pool. The pool and available hub entrances limit the result.
- `level_pool`: allowed levels under `crash_1`, `crash_2` and `crash_3`. Remove unwanted levels.
- `starting_levels`: starting entrances per active hub, capped at the selected regular entrances. Fills the earliest available hub areas first. Later areas start unlocked only if the requested count needs them or the pool has no earlier entrances.
- `level_shuffle`: `off`, `within_campaign` or `across_campaigns`. Across Campaigns can draw any pool level into any active hub. The other modes use only levels belonging to active hubs.
- `starting_character`: `vanilla`, `crash`, or `coco`. Choosing Crash or Coco makes both characters available and selects your preference at startup unless you enable character shuffle. Stages that force a character use their usual character.
- `shuffle_characters: true` starts with your chosen character and puts the other character in the item pool. A missing character locks its stages and hides their entrance labels. With `starting_character: vanilla`, shuffle starts with Crash. The lock follows the destination when levels are shuffled.
- `boxsanity`: 0–100% of the boxes turn into ap locations. There are 5291 boxes across 85 stages.
- `white_gem_checks`, `colored_gem_checks`, `crystal_checks`, `relic_checks`: percentages of collectible locations to select as AP checks. Unselected collectibles stay vanilla or are overwritten by collectible_rewards.
- `collectible_rewards`: per-category `randomized`, `vanilla` or `precollected`. Randomized: Default shuffle behaviour. Vanilla: selected checks keep their normal items. Precollected: randomizes selected checks and gives the unselected collectibles from the start.
- `goal`: `all_cortex`, `cortex_1`, `cortex_2`, `cortex_3`, `level_clears`, `token_hunt` or one of the secret ending goals below.
- `goal_count`: 1–85 distinct regular levels to clear, including secret stages. Applies when `level_clears` is the goal or a Cortex unlock requirement. The target is capped at the selected regular-level count. Set it to 85 to require every selected regular level.
- `require_all_bosses`: `false` (default), `true`, or `cortex_last`. For Cortex goals, `true` requires every boss in the goal campaigns in any order. `cortex_last` also locks each goal campaign's Cortex until its other bosses are defeated.
- `boss_crystal_locks: true` requires 5, 10, 15, 20 or 25 owned crystals from the boss's campaign to enter each Crash 2 and Crash 3 boss.
- `secret_relic_locks: true` requires 5, 10, 15, 20 or 25 Crash 3 relics for Ski Crazed, Hang 'em High's secret entrance, Area 51?, Future Frenzy's secret entrance and Rings of Power respectively. These buttons keep their original stages while the option is enabled.
- `key_checks: true` adds a check for picking up each key in Sunset Vista and Jaws of Darkness.
- `secret_ending_1` requires 20 owned Crash 1 gems and The Great Hall's secret exit.
- `secret_ending_2` requires Hub 5 access, all 25 Crash 2 crystals, all 42 gems, a Cortex clear, and all five secret exits (Air Crash, Bear Down, Un-Bearable, Hangin' Out, and Diggin' It).
- `secret_ending_3` requires Hub 5 access, 25 Crash 3 crystals, 44 gems, 30 relics of any grade, and a Cortex clear.
- `cortex_requirements`: optional list containing `level_clears`, `token_hunt`, or both. With a Cortex goal, every selected requirement must be met before the goal Cortex entrance(s) unlock.
- `token_percentage`: replace 1–100% of the remaining filler slots with AP Tokens (default 20%).
- `token_required_percentage`: collect 1–100% of those tokens to win (default 80%). 
- `death_link` is optional and defaults off. Deaths in bonus rounds do not send DeathLink.
- `crashsanity` is experimental and defaults off.

For a C1 hub with destinations drawn from the whole trilogy:

```yaml
active_hubs: crash_1
level_count: 20
level_shuffle: across_campaigns
goal: cortex_1
```

This draws up to 20 regular levels from the trilogy into C1's overworld.  

Secret-route logic requires **Snow Go's red gem → Air Crash**, **Air Crash's box gem → Bear Down**, and **Road to Ruin's box gem → Diggin' It**.

Totally Bear, Totally Fly, Hot Coco and Eggipus Rex are only reached through their source level's secret exit (Un-Bearable, Hangin' Out, Road Crash and Dino Might! respectively).  
When a secret route is selected, its source levels are selected with it and count toward `level_count`. If a required source was removed from `level_pool`, that route is skipped instead of adding the source back.  
The CB3 secret-room elevator opens automatically while AP is active, without relics or touching a level button first. Its level entrances still follow AP access locks.
Hang 'em High and Future Frenzy's secret entrances keep their native destinations and use that level's Access item, even when its normal entrance is shuffled into another hub.

With Hub Area Locks enabled, each **Crash 1 - Progressive Island Access** opens the next island (two copies total).  
Each **Crash 2 - Progressive Elevator Access** opens the next warp-room floor (four copies total).  
Starting entrances fill the earliest selected hub areas first. Any required later-area copies are granted from the start.
Crash 3 uses a separate **Hub Section Unlock** for each gated section.  
Boss defeats do not open hub areas.

Boss and level-clear goals remember your own clears across restarts.  
Released checks alone do not count as defeats.

Leaving a level returns to the physical entrance used, including shuffled levels in another campaign.
Continue remembers the last hub entrance used in each campaign for this seed and slot, including cross-campaign shuffled levels.

Filler rewards are Wumpa Fruit and 1-Ups. Rewards received on hubs wait until gameplay and apply once.

## Update, disable and troubleshoot

Replace the package's `dinput8.dll` and merge its `CrashNSTAP` folder into the game folder.

To disable AP, close NST and remove `dinput8.dll` from the game folder.

Local profiles, connection settings, display settings and runtime logs are under `%LOCALAPPDATA%/CrashNSTAP/state`
The game-folder loader log is `CrashNSTAP/loader.log`

If a cloud-progress conflict blocks gameplay, close NST and relaunch.  
If the conflict remains, keep `progress-cache.json`, `cloud-conflict.json` and the session log for diagnosis.

Example: collect tokens and clear levels before fighting Cortex:

```yaml
goal: all_cortex
cortex_requirements:
  - level_clears
  - token_hunt
goal_count: 10
token_percentage: 20
token_required_percentage: 80
```
