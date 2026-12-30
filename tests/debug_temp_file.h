// A file of a test's own in the system's temporary directory, removed with it. Its name is unique, so
// that two test programs may run at once.
#pragma once

#include <cstdint>
#include <filesystem>
#include <random>
#include <string>
#include <system_error>

struct DebugTempFile {
    std::filesystem::path path;
    DebugTempFile()
        : path(std::filesystem::temp_directory_path() /
               ("is_debug_" + std::to_string(reinterpret_cast<std::uintptr_t>(this)) + "_" +
                std::to_string(std::random_device{}()) + ".txt")) {}
    ~DebugTempFile() {
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
    }
    DebugTempFile(const DebugTempFile&) = delete;
    DebugTempFile& operator=(const DebugTempFile&) = delete;
};
