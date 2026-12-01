#pragma once
#include <algorithm>
#include <cstdint>
#include <iterator>
#include <string_view>
#include <utility>
#include <vector>

enum class Character : unsigned
{
    vanilla,
    crash,
    coco
};

#include "character_specs.inc"

inline Character required_character(std::string_view level)
{
    const auto match = std::find_if(std::begin(character_stages), std::end(character_stages),
                                    [&](const auto &stage) { return stage.first == level; });
    return match == std::end(character_stages) ? Character::vanilla : match->second;
}

inline bool has_character(Character character, Character starting_character,
                          const std::vector<std::pair<std::int64_t, int>> &items)
{
    if (character == Character::vanilla || character == starting_character)
        return true;
    const auto id = character_items[static_cast<unsigned>(character)];
    return std::any_of(items.begin(), items.end(), [id](const auto &item) { return item.first == id; });
}
