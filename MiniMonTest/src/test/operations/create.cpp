#include "create.h"

#include "..\buffers.h"
#include "..\report.h"
#include "..\target.h"

#include "..\..\error.h"
#include "..\..\handle.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <format>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace mimo;

namespace {

    struct Operation {
        test::Description description;
        uint32_t disposition;
        uint16_t eaValueSize;
        bool impersonating;
    };

    constexpr std::string_view MAJOR = "Create";

    constexpr Operation OPERATIONS[]{
        { { MAJOR, L"create-new",           STATUS_SUCCESS               }, FILE_CREATE, 0u,    false },
        { { MAJOR, L"create-open-missing",  STATUS_OBJECT_NAME_NOT_FOUND }, FILE_OPEN,   0u,    false },
        { { MAJOR, L"create-ea",            STATUS_SUCCESS               }, FILE_CREATE, 8u,    false },
        { { MAJOR, L"create-ea-oversized",  STATUS_SUCCESS               }, FILE_CREATE, 1024u, false },
        { { MAJOR, L"create-impersonating", STATUS_SUCCESS               }, FILE_CREATE, 0u,    true  },
    };

    struct FILE_FULL_EA_INFORMATION {
        ULONG NextEntryOffset;
        UCHAR Flags;
        UCHAR EaNameLength;
        USHORT EaValueLength;
        CHAR EaName[1u];
    };

    std::vector<std::byte> MakeEaBuffer(uint16_t valueSize) {
        constexpr std::string_view NAME = "MINIMON";
        constexpr size_t NAME_OFFSET = offsetof(FILE_FULL_EA_INFORMATION, EaName);
        FILE_FULL_EA_INFORMATION entry{};
        entry.EaNameLength = static_cast<UCHAR>(NAME.size());
        entry.EaValueLength = static_cast<USHORT>(valueSize);

        std::vector<std::byte> buffer(NAME_OFFSET + NAME.size() + 1u + valueSize);
        std::memcpy(buffer.data(), &entry, NAME_OFFSET);
        std::memcpy(buffer.data() + NAME_OFFSET, NAME.data(), NAME.size());

        return buffer;
    }


    bool StartImpersonation() {

        if (!ImpersonateSelf(SecurityImpersonation)) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to impersonate\n";
            error::Display(lastError);

            return false;
        }

        return true;
    }


    NTSTATUS Create(
        std::wstring_view path,
        uint32_t disposition,
        uint32_t options,
        std::span<const std::byte> eaData,
        NtHandle& file
    ) {
        constexpr ACCESS_MASK DESIRED_ACCESS = FILE_GENERIC_READ | FILE_WRITE_DATA | DELETE;
        constexpr ULONG SHARE_ALL = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
        std::wstring objectPath{ path };
        UNICODE_STRING objectName{};
        objectName.Length = static_cast<USHORT>(objectPath.size() * sizeof(wchar_t));
        objectName.MaximumLength = objectName.Length;
        objectName.Buffer = objectPath.data();

        OBJECT_ATTRIBUTES objectAttributes{};
        InitializeObjectAttributes(&objectAttributes, &objectName, OBJ_CASE_INSENSITIVE, nullptr, nullptr);

        std::vector<std::byte> buffer(eaData.begin(), eaData.end());
        IO_STATUS_BLOCK ioStatus{};

        return NtCreateFile(file.Put(), DESIRED_ACCESS, &objectAttributes, &ioStatus, nullptr, FILE_ATTRIBUTE_NORMAL, SHARE_ALL, static_cast<ULONG>(disposition), static_cast<ULONG>(options), buffer.data(), static_cast<ULONG>(buffer.size()));
    }


    bool StopImpersonation() {

        if (!RevertToSelf()) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to revert the impersonation\n";
            error::Display(lastError);

            return false;
        }

        return true;
    }


    // STATUS_OBJECT_NAME_NOT_FOUND is expected because the target is a mount point to a missing directory
    // the record under test is the first create, which NTFS completes with STATUS_REPARSE
    constexpr test::Description REPARSE_DESCRIPTIONS[]{
        { MAJOR, L"create-reparse", STATUS_OBJECT_NAME_NOT_FOUND },
    };

    void RunReparseOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const test::Description& description : REPARSE_DESCRIPTIONS) {
            test::Target target{ ntDirectory, description.name };
            const NTSTATUS createStatus = target.Create(FILE_GENERIC_WRITE, false, true);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target directory\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> mountPoint = test::buffers::MakeMountPoint();
            const NTSTATUS mountPointStatus = target.SetReparsePoint(mountPoint);

            if (!NT_SUCCESS(mountPointStatus)) {
                std::cerr << "Failed to set the target directory mount point\n";
                error::Display(RtlNtStatusToDosError(mountPointStatus));
                report.Print(description, std::nullopt);

                continue;
            }

            NtHandle file;
            const NTSTATUS openStatus = Create(target.GetPath(), FILE_OPEN, FILE_DIRECTORY_FILE, {}, file);
            report.Print(description, openStatus);
        }

        return;
    }


    // the name ends in two components of 255 characters because they and the path above them exceed the 512 characters the filter holds, so the name is cut
    constexpr test::Description LONG_NAME_DESCRIPTIONS[]{
        { MAJOR, L"create-long-name", STATUS_SUCCESS },
    };

    void RunLongNameOperations(std::wstring_view ntDirectory, test::Report& report) {
        constexpr size_t COMPONENT_WCHAR_COUNT = 255u;
        const std::wstring component(COMPONENT_WCHAR_COUNT, L'x');

        for (const test::Description& description : LONG_NAME_DESCRIPTIONS) {
            test::Target target{ ntDirectory, description.name };
            const NTSTATUS createStatus = target.Create(FILE_LIST_DIRECTORY, false, true);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target directory\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(description, std::nullopt);

                continue;
            }

            test::Target parent{ target.GetPath(), component };
            const NTSTATUS parentStatus = parent.Create(FILE_LIST_DIRECTORY, false, true);

            if (!NT_SUCCESS(parentStatus)) {
                std::cerr << "Failed to create the parent directory\n";
                error::Display(RtlNtStatusToDosError(parentStatus));
                report.Print(description, std::nullopt);

                continue;
            }

            const std::wstring path = std::format(L"{}\\{}", parent.GetPath(), component);
            NtHandle file;
            const NTSTATUS longNameStatus = Create(path, FILE_CREATE, FILE_NON_DIRECTORY_FILE, {}, file);
            report.Print(description, longNameStatus);
        }

        return;
    }

}

namespace mimo {

    namespace test {

        namespace operations {

            namespace create {

                bool Run(std::wstring_view ntDirectory, Report& report) {

                    for (const Operation& operation : OPERATIONS) {
                        const std::wstring path = std::format(L"{}\\{}", ntDirectory, operation.description.name);
                        const std::vector<std::byte> eaData = operation.eaValueSize ? MakeEaBuffer(operation.eaValueSize) : std::vector<std::byte>{};

                        if (operation.impersonating && !StartImpersonation()) {
                            report.Print(operation.description, std::nullopt);

                            continue;
                        }

                        NtHandle file;
                        const NTSTATUS status = Create(path, operation.disposition, FILE_NON_DIRECTORY_FILE, eaData, file);

                        const bool reverted = !operation.impersonating || StopImpersonation();
                        report.Print(operation.description, status);

                        if (!reverted) return false;

                    }

                    RunReparseOperations(ntDirectory, report);
                    RunLongNameOperations(ntDirectory, report);

                    return true;
                }

            }

        }

    }

}
