#pragma once

#include <filesystem>
#include <string>

class WindowsSandboxLauncher {
public:
    static bool IsAvailable() noexcept;
    static bool Launch(const std::filesystem::path& stagedFile,
                       const std::filesystem::path& sessionRoot,
                       std::wstring& error);
};
