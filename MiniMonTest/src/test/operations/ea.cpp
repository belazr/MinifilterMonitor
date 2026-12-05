#include "ea.h"

#include "..\report.h"
#include "..\target.h"

#include "..\..\error.h"
#include "..\..\test.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

extern "C" NTSYSAPI NTSTATUS NTAPI NtSetEaFile(
    HANDLE hFile,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize
);

extern "C" NTSYSAPI NTSTATUS NTAPI NtQueryEaFile(
    HANDLE hFile,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize,
    BOOLEAN returnSingleEntry,
    void* pEaList,
    ULONG eaListSize,
    ULONG* pEaIndex,
    BOOLEAN restartScan
);

using namespace mimo;

namespace {

    struct QueryOperation {
        test::Description description;
        uint16_t valueSize;
        uint32_t size;
        uint32_t listSize;
    };

    constexpr std::string_view EA_NAME = "MINIMON";

    struct FILE_GET_EA_INFORMATION {
        ULONG NextEntryOffset;
        UCHAR EaNameLength;
        CHAR EaName[1u];
    };

    constexpr uint32_t EA_LIST_SIZE        = static_cast<uint32_t>(offsetof(FILE_GET_EA_INFORMATION, EaName) + EA_NAME.size() + 1u);
    constexpr uint32_t PADDED_EA_LIST_SIZE = 300u;

    constexpr std::string_view QUERY_MAJOR = "Query EA";

    constexpr QueryOperation QUERY_OPERATIONS[]{
        { { QUERY_MAJOR, L"query-ea",             STATUS_SUCCESS        }, 8u,    1024u, 0u                  },
        { { QUERY_MAJOR, L"query-ea-list",        STATUS_SUCCESS        }, 8u,    1024u, EA_LIST_SIZE        },
        // the EA list is padded because the filter holds 264 bytes of an EA list, so the list is cut behind its only entry
        { { QUERY_MAJOR, L"query-ea-list-padded", STATUS_SUCCESS        }, 8u,    1024u, PADDED_EA_LIST_SIZE },
        { { QUERY_MAJOR, L"query-ea-oversized",   STATUS_SUCCESS        }, 2048u, 4096u, 0u                  },
        { { QUERY_MAJOR, L"query-ea-missing",     STATUS_NO_EAS_ON_FILE }, 0u,    1024u, 0u                  },
    };

    struct FILE_FULL_EA_INFORMATION {
        ULONG NextEntryOffset;
        UCHAR Flags;
        UCHAR EaNameLength;
        USHORT EaValueLength;
        CHAR EaName[1u];
    };

    std::vector<std::byte> MakeEaBuffer(uint16_t valueSize) {
        constexpr size_t NAME_OFFSET = offsetof(FILE_FULL_EA_INFORMATION, EaName);
        FILE_FULL_EA_INFORMATION entry{};
        entry.EaNameLength = static_cast<UCHAR>(EA_NAME.size());
        entry.EaValueLength = static_cast<USHORT>(valueSize);

        std::vector<std::byte> buffer(NAME_OFFSET + EA_NAME.size() + 1u + valueSize);
        std::memcpy(buffer.data(), &entry, NAME_OFFSET);
        std::memcpy(buffer.data() + NAME_OFFSET, EA_NAME.data(), EA_NAME.size());

        return buffer;
    }


    NTSTATUS Set(const test::Target& target, std::span<const std::byte> eaData) {
        std::vector<std::byte> buffer(eaData.begin(), eaData.end());
        IO_STATUS_BLOCK ioStatus{};

        return NtSetEaFile(target.Get(), &ioStatus, buffer.data(), static_cast<ULONG>(buffer.size()));
    }


    std::vector<std::byte> MakeEaListBuffer(uint32_t minSize) {
        constexpr size_t NAME_OFFSET = offsetof(FILE_GET_EA_INFORMATION, EaName);
        FILE_GET_EA_INFORMATION entry{};
        entry.EaNameLength = static_cast<UCHAR>(EA_NAME.size());

        std::vector<std::byte> buffer(minSize > EA_LIST_SIZE ? minSize : EA_LIST_SIZE);
        std::memcpy(buffer.data(), &entry, NAME_OFFSET);
        std::memcpy(buffer.data() + NAME_OFFSET, EA_NAME.data(), EA_NAME.size());

        return buffer;
    }


    NTSTATUS Query(
        const test::Target& target,
        uint32_t size,
        std::span<const std::byte> eaListData
    ) {
        std::vector<std::byte> listBuffer(eaListData.begin(), eaListData.end());
        std::vector<std::byte> buffer(size);
        IO_STATUS_BLOCK ioStatus{};

        return NtQueryEaFile(target.Get(), &ioStatus, buffer.data(), static_cast<ULONG>(buffer.size()), FALSE, listBuffer.data(), static_cast<ULONG>(listBuffer.size()), nullptr, TRUE);
    }


    void RunQueryOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const QueryOperation& operation : QUERY_OPERATIONS) {
            test::Target target{ ntDirectory, operation.description.name };
            const NTSTATUS createStatus = target.Create(FILE_READ_EA | FILE_WRITE_EA);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target file\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> eaData = MakeEaBuffer(operation.valueSize);
            const NTSTATUS setStatus = Set(target, eaData);

            if (!NT_SUCCESS(setStatus)) {
                std::cerr << "Failed to set the target file EA\n";
                error::Display(RtlNtStatusToDosError(setStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> eaListData = operation.listSize ? MakeEaListBuffer(operation.listSize) : std::vector<std::byte>{};
            const NTSTATUS queryStatus = Query(target, operation.size, eaListData);
            report.Print(operation.description, queryStatus);
        }

        return;
    }


    struct SetOperation {
        test::Description description;
        uint16_t valueSize;
    };

    constexpr std::string_view SET_MAJOR = "Set EA";

    constexpr SetOperation SET_OPERATIONS[]{
        { { SET_MAJOR, L"set-ea",           STATUS_SUCCESS }, 8u    },
        { { SET_MAJOR, L"set-ea-oversized", STATUS_SUCCESS }, 2048u },
    };

    void RunSetOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const SetOperation& operation : SET_OPERATIONS) {
            test::Target target{ ntDirectory, operation.description.name };
            const NTSTATUS createStatus = target.Create(FILE_WRITE_EA);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target file\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> eaData = MakeEaBuffer(operation.valueSize);
            const NTSTATUS setStatus = Set(target, eaData);
            report.Print(operation.description, setStatus);
        }

        return;
    }


    // STATUS_INVALID_USER_BUFFER is expected because the buffer NtSetEaFile gets is reserved by VirtualAlloc and never committed, so every read of it faults
    constexpr test::Description SET_RESERVED_DESCRIPTIONS[]{
        { SET_MAJOR, L"set-ea-reserved", STATUS_INVALID_USER_BUFFER },
    };

    std::optional<NTSTATUS> SetReserved(const test::Target& target) {
        constexpr size_t SIZE = 24u;
        void* const pBuffer = VirtualAlloc(nullptr, SIZE, MEM_RESERVE, PAGE_NOACCESS);

        if (!pBuffer) {
            const DWORD lastError = GetLastError();
            std::cerr << "Failed to reserve the EA buffer\n";
            error::Display(lastError);

            return std::nullopt;
        }

        IO_STATUS_BLOCK ioStatus{};
        const NTSTATUS status = NtSetEaFile(target.Get(), &ioStatus, pBuffer, static_cast<ULONG>(SIZE));
        VirtualFree(pBuffer, 0u, MEM_RELEASE);

        return status;
    }


    void RunSetReservedOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const test::Description& description : SET_RESERVED_DESCRIPTIONS) {
            test::Target target{ ntDirectory, description.name };
            const NTSTATUS createStatus = target.Create(FILE_WRITE_EA);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target file\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(description, std::nullopt);

                continue;
            }

            const std::optional<NTSTATUS> setStatus = SetReserved(target);
            report.Print(description, setStatus);
        }

        return;
    }

}

namespace mimo {

    namespace test {

        namespace operations {

            namespace ea {

                void Run(std::wstring_view ntDirectory, Report& report) {
                    RunQueryOperations(ntDirectory, report);
                    RunSetOperations(ntDirectory, report);
                    RunSetReservedOperations(ntDirectory, report);

                    return;
                }

            }

        }

    }

}
