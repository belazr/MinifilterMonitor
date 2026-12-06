#include "test.h"

#include "test\operations.h"
#include "test\stress.h"

#include "error.h"
#include "handle.h"

#include <Windows.h>

#include <cstdint>
#include <filesystem>
#include <format>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

using namespace mimo;

namespace {

    // SeManageVolumePrivilege is removed so that the set quota request makes no persistent change to the machine
    // and set quota and set valid data length return their expected statuses whatever the parent process enabled
    bool RemoveVolumePrivilege() {
        Handle<CloseHandle> token;

        if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES, token.Put())) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to open the process token\n";
            error::Display(lastError);

            return false;
        }

        TOKEN_PRIVILEGES privileges{};
        privileges.PrivilegeCount = 1u;
        privileges.Privileges[0u].Attributes = SE_PRIVILEGE_REMOVED;

        if (!LookupPrivilegeValueW(nullptr, SE_MANAGE_VOLUME_NAME, &privileges.Privileges[0u].Luid)) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to look up the privilege\n";
            error::Display(lastError);

            return false;
        }

        if (!AdjustTokenPrivileges(token.Get(), FALSE, &privileges, 0u, nullptr, nullptr)) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to remove the privilege\n";
            error::Display(lastError);

            return false;
        }

        return true;
    }


    constexpr std::wstring_view EXTENDED_PREFIX = L"\\\\?\\";
    constexpr std::wstring_view DEVICE_PREFIX   = L"\\\\.\\";
    constexpr std::wstring_view UNC_PREFIX      = L"\\\\";

    std::optional<std::wstring> ResolveExtendedDirectory(const std::wstring& path) {
        const uint32_t bufferWcharCount = static_cast<uint32_t>(GetFullPathNameW(path.c_str(), 0u, nullptr, nullptr));
        std::wstring fullPath(bufferWcharCount, L'\0');
        const uint32_t pathWcharCount = static_cast<uint32_t>(GetFullPathNameW(path.c_str(), static_cast<DWORD>(bufferWcharCount), fullPath.data(), nullptr));

        if (!pathWcharCount) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to resolve the directory path\n";
            error::Display(lastError);

            return std::nullopt;
        }

        fullPath.resize(pathWcharCount);

        if (fullPath.ends_with(L'\\')) {
            fullPath.pop_back();
        }

        if (fullPath.starts_with(EXTENDED_PREFIX)) return fullPath;

        if (fullPath.starts_with(DEVICE_PREFIX)) return std::format(L"{}{}", EXTENDED_PREFIX, fullPath.substr(DEVICE_PREFIX.size()));

        if (fullPath.starts_with(UNC_PREFIX)) return std::format(L"{}UNC\\{}", EXTENDED_PREFIX, fullPath.substr(UNC_PREFIX.size()));

        return std::format(L"{}{}", EXTENDED_PREFIX, fullPath);
    }


    bool RemoveWorkDirectory(std::wstring_view path) {
        std::error_code errorCode;
        std::filesystem::remove_all(path, errorCode);

        if (errorCode.value() != ERROR_SUCCESS) {
            std::cerr << "Failed to remove the work directory\n";
            error::Display(static_cast<DWORD>(errorCode.value()));

            return false;
        }

        return true;
    }


    std::optional<std::wstring> CreateWorkDirectory(std::wstring_view directory) {
        constexpr std::wstring_view NAME = L"MiniMonTest.tmp";
        const std::wstring path = std::format(L"{}\\{}", directory, NAME);

        if (!RemoveWorkDirectory(path)) return std::nullopt;

        std::error_code errorCode;
        std::filesystem::create_directory(path, errorCode);

        if (errorCode.value() != ERROR_SUCCESS) {
            std::cerr << "Failed to create the work directory\n";
            error::Display(static_cast<DWORD>(errorCode.value()));

            return std::nullopt;
        }

        return path;
    }

}

namespace mimo {

    namespace test {

        bool Run(std::wstring_view directory, std::optional<uint32_t> stressSeconds) {

            if (!RemoveVolumePrivilege()) return false;

            const std::optional<std::wstring> extendedDirectory = ResolveExtendedDirectory(std::wstring{ directory });

            if (!extendedDirectory.has_value()) return false;

            const std::optional<std::wstring> workDirectory = CreateWorkDirectory(*extendedDirectory);

            if (!workDirectory.has_value()) return false;

            const std::wstring ntDirectory = std::format(L"\\??\\{}", std::wstring_view{ *workDirectory }.substr(EXTENDED_PREFIX.size()));
            const bool succeeded = stressSeconds.has_value() ? stress::Run(ntDirectory, *stressSeconds) : operations::Run(ntDirectory);
            const bool removed = RemoveWorkDirectory(*workDirectory);

            return succeeded && removed;
        }

    }

}
