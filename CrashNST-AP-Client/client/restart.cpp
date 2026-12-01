#include "standalone.h"
#include "session.h"
#include <chrono>
#include <cstring>
#include <memory>
#include <wincrypt.h>

namespace
{
    constexpr wchar_t restart_script[] =
#include "restart_steam.inc"
        ;
    // cross-process protection requires a whole number of 16-byte blocks
    constexpr DWORD password_capacity = 4096;
    struct RestartSecret
    {
        // the restart helper sets the first word when it is ready to preserve the handoff
        LONG unread;
        BOOL fresh_profile;
        DWORD source_pid;
        alignas(16) char password[password_capacity];
    };
    using Handle = std::unique_ptr<void, decltype(&CloseHandle)>;
    using RestartView = std::unique_ptr<RestartSecret, decltype(&UnmapViewOfFile)>;

    std::wstring restart_mapping(const std::string &profile)
    {
        const auto digest = state_digest(standalone::state_directory().lexically_normal().u8string() + '\n' + profile);
        return L"Local\\CrashNSTAPRestart-v3-" + std::wstring(digest.begin(), digest.end());
    }

    RestartView restart_view(HANDLE mapping)
    {
        return RestartView(
            static_cast<RestartSecret *>(MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(RestartSecret))),
            UnmapViewOfFile);
    }

    bool write_restart(RestartSecret &data, const std::string &password, bool fresh_profile)
    {
        if (password.size() >= password_capacity)
            return false;
        alignas(16) char secret[password_capacity]{};
        std::memcpy(secret, password.c_str(), password.size() + 1);
        const bool protected_password = CryptProtectMemory(secret, password_capacity, CRYPTPROTECTMEMORY_SAME_LOGON);
        if (protected_password)
        {
            data.fresh_profile = fresh_profile;
            data.source_pid = GetCurrentProcessId();
            std::memcpy(data.password, secret, password_capacity);
        }
        SecureZeroMemory(secret, sizeof(secret));
        return protected_password;
    }

    std::wstring powershell_command(const std::filesystem::path &powershell, const std::wstring &script)
    {
        const auto *bytes = reinterpret_cast<const BYTE *>(script.data());
        const auto length = static_cast<DWORD>(script.size() * sizeof(wchar_t));
        DWORD size = 0;
        const DWORD flags = CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF;
        if (!CryptBinaryToStringW(bytes, length, flags, nullptr, &size))
            return {};
        std::wstring encoded(size, L'\0');
        if (!CryptBinaryToStringW(bytes, length, flags, encoded.data(), &size))
            return {};
        encoded.resize(size);
        return L"\"" + powershell.wstring() + L"\" -NoProfile -NonInteractive -WindowStyle Hidden -EncodedCommand " +
               encoded;
    }
} // namespace

bool standalone::special_k_loaded()
{
    const auto module = GetModuleHandleW(L"SpecialK64.dll");
    return module && GetProcAddress(module, "SKX_GetInjectedPIDs");
}

bool standalone::request_restart(const std::string &profile, const std::string &password, bool fresh_profile,
                                 bool manual)
{
    static Handle handoff(nullptr, CloseHandle);
    static std::wstring pending_name;
    static bool pending_manual = false;
    static std::chrono::steady_clock::time_point retry_after;
    if (!manual && std::chrono::steady_clock::now() < retry_after)
        return true;
    const auto name = restart_mapping(profile);
    if (handoff && pending_manual)
    {
        const auto pending = restart_view(handoff.get());
        if (pending && InterlockedCompareExchange(&pending->unread, 1, 1) == 1)
        {
            if (manual && name == pending_name)
                return write_restart(*pending, password, fresh_profile);
            InterlockedExchange(&pending->unread, 0);
        }
    }

    wchar_t system[MAX_PATH]{};
    const auto length = GetSystemDirectoryW(system, std::size(system));
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!length || length >= std::size(system) ||
        !GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return false;
    ULARGE_INTEGER timestamp{};
    timestamp.HighPart = created.dwHighDateTime;
    timestamp.LowPart = created.dwLowDateTime;
    const auto pid = std::to_wstring(GetCurrentProcessId());
    const auto start = std::to_wstring(timestamp.QuadPart);
    handoff.reset();
    Handle mapping(
        CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(RestartSecret), name.c_str()),
        CloseHandle);
    if (!mapping || GetLastError() == ERROR_ALREADY_EXISTS)
        return false;
    const auto data = restart_view(mapping.get());
    if (!data || !write_restart(*data, password, fresh_profile))
        return false;
    const auto script = L"$oldId=" + pid + L"; $created=" + start + L"; $restartMapping='" + name +
                        L"'; $manualRestart=" + (manual ? L"$true" : L"$false") + restart_script;
    const auto powershell = std::filesystem::path(system) / L"WindowsPowerShell/v1.0/powershell.exe";
    auto command = powershell_command(powershell, script);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    if (command.empty() || !CreateProcessW(powershell.c_str(), command.data(), nullptr, nullptr, FALSE,
                                           CREATE_NO_WINDOW, nullptr, nullptr, &startup, &child))
        return false;
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    if (manual)
    {
        // ensure the desktop helper owns a handle before telling the player to close NST
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(4);
        while (InterlockedCompareExchange(&data->unread, 1, 1) != 1)
        {
            if (std::chrono::steady_clock::now() >= deadline)
                return false;
            Sleep(25);
        }
    }
    else
        retry_after = std::chrono::steady_clock::now() + std::chrono::seconds(20);
    handoff.reset(mapping.release());
    pending_name = name;
    pending_manual = manual;
    return true;
}

std::optional<std::string> standalone::restart_password(const std::string &profile, bool &fresh_profile)
{
    const auto name = restart_mapping(profile);
    const Handle mapping(OpenFileMappingW(FILE_MAP_WRITE, FALSE, name.c_str()), CloseHandle);
    if (!mapping)
        return {};
    const auto data = restart_view(mapping.get());
    if (!data || InterlockedCompareExchange(&data->unread, 1, 1) != 1)
        return {};
    const Handle source(OpenProcess(SYNCHRONIZE, FALSE, data->source_pid), CloseHandle);
    if (source ? WaitForSingleObject(source.get(), 0) != WAIT_OBJECT_0 : GetLastError() != ERROR_INVALID_PARAMETER)
        return {};
    if (InterlockedCompareExchange(&data->unread, 0, 1) != 1)
        return {};
    fresh_profile = data->fresh_profile != FALSE;
    alignas(16) char password[password_capacity]{};
    std::memcpy(password, data->password, password_capacity);
    SecureZeroMemory(data->password, password_capacity);
    if (!CryptUnprotectMemory(password, password_capacity, CRYPTPROTECTMEMORY_SAME_LOGON))
    {
        SecureZeroMemory(password, sizeof(password));
        return std::string{};
    }
    password[password_capacity - 1] = '\0';
    std::string result(password);
    SecureZeroMemory(password, sizeof(password));
    return result;
}
