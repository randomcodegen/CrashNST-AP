#pragma once
#include "character_options.h"
#include <cstdint>

namespace ingame
{
    void configure_characters(Character starting, bool crash, bool coco);
    void prepare_character_start(std::uintptr_t destination);
    void update_character_unlocks(std::uintptr_t message_sender);
} // namespace ingame
