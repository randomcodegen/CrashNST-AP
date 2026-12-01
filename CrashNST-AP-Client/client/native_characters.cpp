#include "native_characters.h"
#include "engine_memory.h"
#include "function_hook.h"
#include "game_memory.h"
#include <atomic>
#include <iostream>
#include <mutex>

namespace ingame
{
    namespace
    {
        using namespace engine_memory;
        FunctionHook character_default_hook, character_bool_hook, character_load_hook;
        constexpr Address native_bool_get = 0x4e4610, native_bool_set = 0x502000;
        constexpr Address native_string_init = 0xdce380, native_string_copy = 0xdce680;
        constexpr Address native_default_store = 0x76e940;
        constexpr char c2_hub_path[] = "crash2/l200_hub/l200_hub";
        struct CharacterHandoff
        {
            Address sender, event, arguments, animation;
            const char *name;
        };
        constexpr CharacterHandoff to_crash{77140, 74388, 77220, 77316,
                                            "Crash_Coco_Manager.New_Graph_Event_1_id_cw5ur0cu"};
        constexpr CharacterHandoff to_coco{77500, 77580, 78580, 78676,
                                           "Crash_Coco_Manager.New_Graph_Event_1_id_wzjucboa"};
        constexpr unsigned crash_owned = 4, coco_owned = 8, both_owned = crash_owned | coco_owned;
        std::atomic<unsigned> character_options{0};
        std::atomic<bool> starting_preference_pending{false};
        // zero means no request, one means the previous scene was outside the hub
        std::atomic<Address> c2_start_previous_actor{0};

        std::array<Address, 5> character_variables()
        {
            static std::mutex mutex;
            static Address registry = 0;
            static std::array<Address, 5> variables{};
            static ULONGLONG retry = 0;
            static std::string error;
            std::lock_guard lock(mutex);
            const auto context = value<Address>(base() + 0x1acbe40);
            if (registry != context)
            {
                registry = context;
                variables = {};
                retry = 0;
            }
            const auto now = GetTickCount64();
            if (context && now >= retry && std::find(variables.begin(), variables.end(), 0) != variables.end())
            {
                retry = now + 250;
                try
                {
                    variables = read_character_variables(GetCurrentProcess(), base());
                    error.clear();
                }
                catch (const std::exception &e)
                {
                    if (error != e.what())
                        std::cerr << "Character unlock discovery: " << e.what() << '\n';
                    error = e.what();
                }
            }
            return variables;
        }

        bool character_variable_value(Address variable)
        {
            const auto original = reinterpret_cast<bool (*)(Address)>(base() + native_bool_get);
            const auto options = character_options.load();
            if (options && variable)
            {
                const auto variables = character_variables();
                if (variable == variables.back() && (options & both_owned) != both_owned)
                    return false;
                if (std::find(variables.begin(), variables.end() - 1, variable) != variables.end() - 1)
                    return (options & coco_owned) != 0;
            }
            return original(variable);
        }

        void apply_starting_preference(Address preference, unsigned options)
        {
            const auto selected = value<Address>(preference);
            if (starting_preference_pending.exchange(false) || (options & both_owned) != both_owned || !selected ||
                !value<char>(selected))
            {
                const auto name = (options & 3) == static_cast<unsigned>(Character::coco) ? "Coco" : "Crash";
                if (string(selected) != name)
                {
                    Address text = 0;
                    reinterpret_cast<void (*)(Address *, const char *)>(base() + native_string_init)(&text, name);
                    // the native setter consumes the temporary string and releases its reference
                    reinterpret_cast<void (*)(Address *)>(base() + native_default_store)(&text);
                }
            }
        }

        Address default_character(Address output)
        {
            // the engine checks the destination's OverrideCharacter separately before asking for this preference
            const auto world = reinterpret_cast<Address (*)()>(base() + 0x28130)();
            const auto preference = world + 0xc0;
            const auto copy = reinterpret_cast<Address (*)(Address, Address)>(base() + native_string_copy);
            if (const auto options = character_options.load(); options)
                apply_starting_preference(preference, options);
            return copy(output, preference);
        }

        void apply_c2_starting_character(unsigned options, Address message_sender)
        {
            auto previous_actor = c2_start_previous_actor.load();
            if (!previous_actor)
                return;
            const auto world = value<Address>(base() + 0x1a64690);
            if (string(value<Address>(world + 184)) != c2_hub_path)
                return;
            const auto players = list(value<Address>(value<Address>(base() + 0x1a665e8) + 16), 12);
            if (players.size() != 1)
                return;
            const auto slot = players.front(), crash = resolve(value<Address>(slot + 16));
            if (crash == previous_actor || !typed(crash, 0x1592220) ||
                string(value<Address>(crash + 128)) != "Hero_Crash")
                return;
            for (const auto component : list(value<Address>(crash + 24), 128))
            {
                const auto meta = value<Address>(component + 56);
                if (!typed(component, 0x13bbbd0) || value<Address>(component + 24) != crash ||
                    !(value<unsigned>(component + 32) & 1) || (value<unsigned>(component + 32) & 24) ||
                    !(value<unsigned char>(component + 40) & 1) || !typed(meta, 0x1745d78) || meta < 85188 ||
                    value<unsigned>(meta + 24) != 84 || value<unsigned short>(meta + 90) != 569 ||
                    string(value<Address>(meta + 16)) != "Scripts.Graph.Crash_Coco_Manager")
                    continue;
                const auto coco = resolve(value<Address>(component + 80));
                if (!typed(coco, 0x1592220) || string(value<Address>(coco + 128)) != "Coco_Character")
                    return;
                const auto current = string(value<Address>(component + 192));
                const bool controls_crash = current == "Crash" && value<unsigned char>(crash + 341) == 1 &&
                                            resolve(value<Address>(crash + 328)) == slot;
                const bool controls_coco = current == "Coco" && value<unsigned char>(coco + 341) == 1 &&
                                           resolve(value<Address>(coco + 328)) == slot;
                // both native listeners wait for the character manager to finish an existing swap
                if ((!controls_crash && !controls_coco) || value<unsigned char>(component + 168))
                    return;
                apply_starting_preference(world + 0xc0, options);
                const bool want_coco = string(value<Address>(world + 0xc0)) == "Coco";
                if (want_coco != controls_coco)
                {
                    // C2 can leave its placed Crash actor in control after setting the HUD preference
                    // run the manager's native handoff with its empty animation argument
                    const auto slab = meta - 85188;
                    const auto &handoff = want_coco ? to_coco : to_crash;
                    const auto node = slab + handoff.sender, event = slab + handoff.event;
                    const auto args = slab + handoff.arguments, animation = slab + handoff.animation;
                    if (!typed(node, 0x13bc390) || !typed(event, 0x17b6578) || !typed(args, 0x1745070) ||
                        value<Address>(node + 16) != event || value<Address>(node + 24) != slab + 52812 ||
                        !typed(slab + 52812, 0x13bbcb8) || value<Address>(node + 32) != args ||
                        value<unsigned>(node + 40) != 7 || value<unsigned char>(node + 64) != 1 ||
                        value<Address>(value<Address>(args + 32)) != animation || !typed(animation, 0x1755b20) ||
                        value<char>(value<Address>(animation + 24)) ||
                        string(value<Address>(event + 16)) != handoff.name)
                        return;
                    std::array<unsigned char, 16> prefix{};
                    if (!read(message_sender, prefix) ||
                        prefix != std::array<unsigned char, 16>{0x40, 0x53, 0x55, 0x56, 0x57, 0x41, 0x57, 0x48, 0x83,
                                                                0xec, 0x40, 0x48, 0x83, 0x79, 0x10, 0})
                        return;
                    if (!c2_start_previous_actor.compare_exchange_strong(previous_actor, 0))
                        return;
                    std::array<Address, 6> context{component};
                    reinterpret_cast<Address (*)(Address, Address)>(message_sender)(
                        node, reinterpret_cast<Address>(context.data()));
                }
                else
                    c2_start_previous_actor.compare_exchange_strong(previous_actor, 0);
                return;
            }
        }

        void character_save_loaded(Address operation, Address result, bool success)
        {
            if (success && character_options.load() && typed(operation, 0x15ed478))
            {
                const auto destination_getter = value<Address>(value<Address>(operation) + 200);
                const auto destination = destination_getter == base() + 0x830fc0
                                             ? reinterpret_cast<Address (*)(Address)>(destination_getter)(operation)
                                             : 0;
                prepare_character_start(destination);
            }
            reinterpret_cast<void (*)(Address, Address, bool)>(character_load_hook.original)(operation, result,
                                                                                             success);
        }
    } // namespace

    void configure_characters(Character starting, bool crash, bool coco)
    {
        if (starting == Character::vanilla)
        {
            character_options = 0;
            c2_start_previous_actor = 0;
            return;
        }
        if (!character_default_hook.installed || !character_bool_hook.installed || !character_load_hook.installed)
        {
            if (!code_matches(native_string_init,
                              std::array<unsigned char, 16>{0x48, 0x89, 0x5c, 0x24, 8, 0x57, 0x48, 0x83, 0xec, 0x20,
                                                            0x48, 0x8b, 0xfa, 0x48, 0x8b, 0xd9}) ||
                !code_matches(native_default_store,
                              std::array<unsigned char, 14>{0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0xe8,
                                                            0xe2, 0x97, 0x8b, 0xff}) ||
                !code_matches(native_bool_set,
                              std::array<unsigned char, 15>{0x48, 0x89, 0x5c, 0x24, 8, 0x48, 0x89, 0x74, 0x24, 0x10,
                                                            0x57, 0x48, 0x83, 0xec, 0x40}))
                throw FunctionHookNotReady("Game character functions differ from the verified build");
            character_bool_hook.replace(
                0x683020, {0xe9, 0x3b, 0x2c, 0xe6, 0xff, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc},
                reinterpret_cast<Address>(character_variable_value));
            character_default_hook.replace(
                0x756220, {0x40, 0x53, 0x48, 0x83, 0xec, 0x20, 0x48, 0x8b, 0xd9, 0xe8, 0x02, 0x1f, 0x8d, 0xff},
                reinterpret_cast<Address>(default_character));
            // successful CGuiCrashSaveSlotOperationLoad results can load a hub without the title-screen route
            character_load_hook.attach(0x8175e0, {0x48, 0x89, 0x5c, 0x24, 0x10, 0x55, 0x56, 0x57, 0x48, 0x8d,
                                                  0x6c, 0x24, 0xb9, 0x48, 0x81, 0xec, 0,    1,    0,    0},
                                       reinterpret_cast<Address>(character_save_loaded));
        }
        const auto next = static_cast<unsigned>(starting) | (crash ? crash_owned : 0) | (coco ? coco_owned : 0);
        if ((character_options.load() & 3) != (next & 3))
            starting_preference_pending = true;
        character_options = next;
    }

    void prepare_character_start(std::uintptr_t destination)
    {
        starting_preference_pending = true;
        c2_start_previous_actor = 0;
        if (typed(destination, 0x13d0fb0) && string(value<Address>(destination + 16)) == c2_hub_path)
        {
            const auto world = value<Address>(base() + 0x1a64690);
            const auto players = list(value<Address>(value<Address>(base() + 0x1a665e8) + 16), 12);
            const auto current = string(value<Address>(world + 184)) == c2_hub_path && players.size() == 1
                                     ? resolve(value<Address>(players.front() + 16))
                                     : 0;
            c2_start_previous_actor = current ? current : 1;
        }
    }

    void update_character_unlocks(std::uintptr_t message_sender)
    {
        const auto options = character_options.load();
        if (!options)
            return;
        const auto save_manager = value<Address>(base() + 0x1a69a98);
        if (!value<Address>(value<Address>(save_manager + 32) + 0x21f8))
            return;
        const auto variables = character_variables();
        const auto want_coco = (options & coco_owned) != 0;
        for (auto it = variables.begin(); it != variables.end() - 1; ++it)
            if (typed(*it, 0x155ebf0) &&
                reinterpret_cast<bool (*)(Address)>(base() + native_bool_get)(*it) != want_coco)
                reinterpret_cast<void (*)(Address, bool)>(base() + native_bool_set)(*it, want_coco);
        apply_c2_starting_character(options, message_sender);
    }
} // namespace ingame
