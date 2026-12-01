#include "readwrite.h"

#include "..\report.h"
#include "..\target.h"

#include "..\..\error.h"
#include "..\..\test.h"

#include "..\..\..\..\inc\kernel.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

extern "C" NTSYSAPI NTSTATUS NTAPI NtWriteFile(
    HANDLE hFile,
    HANDLE hEvent,
    PIO_APC_ROUTINE pApcRoutine,
    void* pApcContext,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize,
    LARGE_INTEGER* pByteOffset,
    ULONG* pKey
);

extern "C" NTSYSAPI NTSTATUS NTAPI NtReadFile(
    HANDLE hFile,
    HANDLE hEvent,
    PIO_APC_ROUTINE pApcRoutine,
    void* pApcContext,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize,
    LARGE_INTEGER* pByteOffset,
    ULONG* pKey
);

using namespace mimo;

namespace {

    struct ReadOperation {
        test::Description description;
        uint32_t fileSize;
        uint32_t size;
        uint32_t key;
    };

    constexpr std::string_view READ_MAJOR = "Read";

    constexpr ReadOperation READ_OPERATIONS[]{
        { { READ_MAJOR, L"read",             STATUS_SUCCESS     }, 16u, 16u, 0u      },
        { { READ_MAJOR, L"read-oversized",   STATUS_SUCCESS     }, 64u, 64u, 0u      },
        { { READ_MAJOR, L"read-short",       STATUS_SUCCESS     }, 16u, 64u, 0u      },
        { { READ_MAJOR, L"read-end-of-file", STATUS_END_OF_FILE }, 0u,  16u, 0u      },
        { { READ_MAJOR, L"read-key",         STATUS_SUCCESS     }, 16u, 16u, 0x4D4Du },
    };

    constexpr std::byte FILL{ 0x4D };

    NTSTATUS Write(
        const test::Target& target,
        std::span<const std::byte> fileData,
        int64_t offset
    ) {
        std::vector<std::byte> buffer(fileData.begin(), fileData.end());
        LARGE_INTEGER byteOffset{};
        byteOffset.QuadPart = offset;

        IO_STATUS_BLOCK ioStatus{};

        return NtWriteFile(target.Get(), nullptr, nullptr, nullptr, &ioStatus, buffer.data(), static_cast<ULONG>(buffer.size()), &byteOffset, nullptr);
    }


    NTSTATUS Read(
        const test::Target& target,
        uint32_t size,
        ULONG* pKey
    ) {
        std::vector<std::byte> buffer(size);
        LARGE_INTEGER byteOffset{};
        IO_STATUS_BLOCK ioStatus{};

        return NtReadFile(target.Get(), nullptr, nullptr, nullptr, &ioStatus, buffer.data(), static_cast<ULONG>(buffer.size()), &byteOffset, pKey);
    }


    void RunReadOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const ReadOperation& operation : READ_OPERATIONS) {
            test::Target target{ ntDirectory, operation.description.name };
            const NTSTATUS createStatus = target.Create(FILE_READ_DATA | FILE_WRITE_DATA);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target file\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> fileData(operation.fileSize, FILL);
            const NTSTATUS writeStatus = Write(target, fileData, 0);

            if (!NT_SUCCESS(writeStatus)) {
                std::cerr << "Failed to write the target file\n";
                error::Display(RtlNtStatusToDosError(writeStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            ULONG key = static_cast<ULONG>(operation.key);
            const NTSTATUS readStatus = Read(target, operation.size, operation.key ? &key : nullptr);
            report.Print(operation.description, readStatus);
        }

        return;
    }


    struct WriteOperation {
        test::Description description;
        uint32_t size;
        int64_t offset;
    };

    constexpr std::string_view WRITE_MAJOR = "Write";

    constexpr WriteOperation WRITE_OPERATIONS[]{
        { { WRITE_MAJOR, L"write",             STATUS_SUCCESS }, 16u, 0                                 },
        { { WRITE_MAJOR, L"write-oversized",   STATUS_SUCCESS }, 64u, 0                                 },
        { { WRITE_MAJOR, L"write-end-of-file", STATUS_SUCCESS }, 16u, kernel::FILE_WRITE_TO_END_OF_FILE },
    };

    void RunWriteOperations(std::wstring_view ntDirectory, test::Report& report) {

        for (const WriteOperation& operation : WRITE_OPERATIONS) {
            test::Target target{ ntDirectory, operation.description.name };
            const NTSTATUS createStatus = target.Create(FILE_WRITE_DATA);

            if (!NT_SUCCESS(createStatus)) {
                std::cerr << "Failed to create the target file\n";
                error::Display(RtlNtStatusToDosError(createStatus));
                report.Print(operation.description, std::nullopt);

                continue;
            }

            const std::vector<std::byte> fileData(operation.size, FILL);
            const NTSTATUS writeStatus = Write(target, fileData, operation.offset);
            report.Print(operation.description, writeStatus);
        }

        return;
    }

}

namespace mimo {

    namespace test {

        namespace operations {

            namespace readwrite {

                void Run(std::wstring_view ntDirectory, Report& report) {
                    RunReadOperations(ntDirectory, report);
                    RunWriteOperations(ntDirectory, report);

                    return;
                }

            }

        }

    }

}
