#pragma once
#include <cstdint>
#include <initializer_list>
#include <vector>
#include <stdexcept>
namespace ingame
{
    struct FunctionHookNotReady : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };
    // trampoline prefixes end on instruction boundaries and contain no relative operands
    struct FunctionHook
    {
        std::uintptr_t rva = 0, original = 0;
        std::vector<unsigned char> before, patched;
        bool installed = false;
        static std::vector<unsigned char> jump(std::uintptr_t destination, unsigned size);
        void write(const std::vector<unsigned char> &from, const std::vector<unsigned char> &to);
        void attach(std::uintptr_t at, std::initializer_list<unsigned char> prefix, std::uintptr_t callback);
        void replace(std::uintptr_t at, std::initializer_list<unsigned char> instructions, std::uintptr_t callback);
        void restore();
    private:
        void install();
    };
} // namespace ingame
