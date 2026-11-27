#pragma once

#include <filesystem>
#include <string>
#include <vector>

// Keeps dropped files in a per-session staging folder. This is file organization,
// not filesystem virtualization or a security boundary.
class StorageVirtualizer {
public:
    StorageVirtualizer();
    ~StorageVirtualizer();
    StorageVirtualizer(const StorageVirtualizer&) = delete;
    StorageVirtualizer& operator=(const StorageVirtualizer&) = delete;

    bool CreateSession(std::wstring& error);
    bool StageFile(const std::filesystem::path& source,
                   std::filesystem::path& stagedPath,
                   std::wstring& error);
    void DestroySession() noexcept;
    const std::filesystem::path& Root() const noexcept { return root_; }
    const std::vector<std::filesystem::path>& Files() const noexcept { return files_; }

private:
    std::filesystem::path root_;
    std::vector<std::filesystem::path> files_;
};
