#pragma once
#include <windows.h>
#include <filesystem>
#include <iosfwd>
#include <optional>
#include <string>

namespace standalone
{
    bool save_ready();
    bool special_k_loaded();
    bool request_restart(const std::string &profile, const std::string &password, bool fresh_profile, bool manual);
    std::optional<std::string> restart_password(const std::string &profile, bool &fresh_profile);
    std::filesystem::path state_directory();
    std::filesystem::path connection_file();
    void bind_saves(const std::filesystem::path &appdata);
}

// AP loop started by the DLL bootstrap
int nst_client_main(std::string server, std::string slot, std::string password, bool fresh_profile);
bool nst_verify_executable(const std::filesystem::path &path, std::ostream &log);
