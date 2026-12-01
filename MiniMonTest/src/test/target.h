#pragma once

#include "..\handle.h"

#include <Windows.h>
#include <winternl.h>

#include <string>
#include <string_view>

namespace mimo {

    namespace test {

        class Target final {
        public:
            explicit Target(std::wstring_view ntDirectory, std::wstring_view name);

            Target(const Target&) = delete;

            Target& operator=(const Target&) = delete;

            NTSTATUS Create(
                ACCESS_MASK desiredAccess,
                bool asynchronous = false,
                bool directory = false
            );

            NTSTATUS SetMountPoint() const;

            HANDLE Get() const;

            std::wstring_view GetPath() const;

        private:
            std::wstring path;
            NtHandle file;
        };

    }

}
