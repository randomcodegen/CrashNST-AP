#pragma once
#include "dinput_enumeration.h"
#include <array>
#include <cstdint>
#include <cstring>

inline constexpr std::uintptr_t nst_directinput_object_rva = 0x1abcd88;
inline constexpr std::uintptr_t nst_controller_poll_rva = 0xb630af;

// Win64 writes the fifth argument into the caller's stack before dispatching EnumDevices
inline constexpr std::array<unsigned char, 14> nst_controller_poll{0x48, 0x8b, 0x01, 0xc7, 0x44, 0x24, 0x20,
                                                                   0x01, 0,    0,    0,    0xff, 0x50, 0x20};

inline bool redirect_controller_poll(void *site, DirectInputEnumeration::Scan callback)
{
    std::array<unsigned char, nst_controller_poll.size()> actual{};
    SIZE_T read = 0;
    if (!ReadProcessMemory(GetCurrentProcess(), site, actual.data(), actual.size(), &read) || read != actual.size() ||
        actual != nst_controller_poll)
        return false;

    // keep the call's return address in the original function so its unwind information still applies
    const auto aligned = reinterpret_cast<std::uintptr_t>(site) & ~std::uintptr_t(0xffff);
    void *slot = nullptr;
    for (std::uintptr_t distance = 0x10000; !slot && distance < 0x7fff0000; distance += 0x10000)
        for (const auto address : {aligned + distance, aligned > distance ? aligned - distance : 0})
        {
            MEMORY_BASIC_INFORMATION region{};
            if (!address || !VirtualQuery(reinterpret_cast<void *>(address), &region, sizeof(region)) ||
                region.State != MEM_FREE || region.RegionSize < sizeof(callback))
                continue;
            slot = VirtualAlloc(reinterpret_cast<void *>(address), sizeof(callback), MEM_COMMIT | MEM_RESERVE,
                                PAGE_READWRITE);
            if (slot)
                break;
        }
    if (!slot)
        return false;

    std::memcpy(slot, &callback, sizeof(callback));
    DWORD protection = 0;
    if (!VirtualProtect(slot, sizeof(callback), PAGE_READONLY, &protection) ||
        !VirtualProtect(site, actual.size(), PAGE_EXECUTE_READWRITE, &protection))
    {
        VirtualFree(slot, 0, MEM_RELEASE);
        return false;
    }
    std::array<unsigned char, nst_controller_poll.size()> replacement{0xc7, 0x44, 0x24, 0x20, 0x01, 0, 0,
                                                                      0,    0xff, 0x15, 0,    0,    0, 0};
    const auto displacement =
        static_cast<std::int32_t>(reinterpret_cast<std::intptr_t>(slot) - reinterpret_cast<std::intptr_t>(site) -
                                  static_cast<std::intptr_t>(replacement.size()));
    std::memcpy(replacement.data() + 10, &displacement, sizeof(displacement));
    const bool matches = std::memcmp(site, actual.data(), actual.size()) == 0;
    if (matches)
        std::memcpy(site, replacement.data(), replacement.size());
    DWORD ignored = 0;
    VirtualProtect(site, actual.size(), protection, &ignored);
    if (matches)
        FlushInstructionCache(GetCurrentProcess(), site, replacement.size());
    else
        VirtualFree(slot, 0, MEM_RELEASE);
    return matches;
}
