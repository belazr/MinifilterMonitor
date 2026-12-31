#include "filesystem.h"

#include "..\buffers.h"
#include "..\report.h"
#include "..\target.h"

#include "..\..\error.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winioctl.h>
#include <winternl.h>

#include <cstddef>
#include <cstdint>
#include <iostream>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

extern "C" NTSYSAPI NTSTATUS NTAPI NtFsControlFile(
    HANDLE hFile,
    HANDLE hEvent,
    PIO_APC_ROUTINE pApcRoutine,
    void* pApcContext,
    IO_STATUS_BLOCK* pIoStatus,
    ULONG fsControlCode,
    void* pInputBuffer,
    ULONG inputSize,
    void* pOutputBuffer,
    ULONG outputSize
);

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

using namespace mimo;

namespace {

    struct Operation {
        test::Description description;
        uint32_t fsControlCode;
        uint32_t outputSize;
        bool directory;
    };

    constexpr uint32_t STATISTICS_SIZE    = static_cast<uint32_t>(sizeof(FILESYSTEM_STATISTICS));
    constexpr uint32_t STATISTICS_EX_SIZE = static_cast<uint32_t>(sizeof(FILESYSTEM_STATISTICS_EX));

    constexpr uint32_t UNKNOWN_IN_DIRECT_CODE = CTL_CODE(FILE_DEVICE_FILE_SYSTEM, 4095u, METHOD_IN_DIRECT, FILE_ANY_ACCESS);

    constexpr std::string_view MAJOR = "File system control";

    constexpr Operation OPERATIONS[]{
        { { MAJOR, L"filesystem-get-compression",               STATUS_SUCCESS                }, FSCTL_GET_COMPRESSION,               1024u,              false },
        { { MAJOR, L"filesystem-set-compression",               STATUS_SUCCESS                }, FSCTL_SET_COMPRESSION,               1024u,              false },
        // the output size is one FILESYSTEM_STATISTICS because NTFS answers more than that per processor, so the status is STATUS_BUFFER_OVERFLOW whatever the processor count
        { { MAJOR, L"filesystem-get-statistics",                STATUS_BUFFER_OVERFLOW        }, FSCTL_FILESYSTEM_GET_STATISTICS,     STATISTICS_SIZE,    false },
        { { MAJOR, L"filesystem-get-ntfs-volume-data",          STATUS_SUCCESS                }, FSCTL_GET_NTFS_VOLUME_DATA,          1024u,              false },
        // the output size is 0 because NTFS answers FSCTL_SET_REPARSE_POINT with STATUS_INVALID_PARAMETER when an output buffer is passed
        { { MAJOR, L"filesystem-set-reparse-point",             STATUS_SUCCESS                }, FSCTL_SET_REPARSE_POINT,             0u,                 true  },
        { { MAJOR, L"filesystem-get-reparse-point",             STATUS_SUCCESS                }, FSCTL_GET_REPARSE_POINT,             1024u,              true  },
        // the output size is 0 because NTFS answers FSCTL_DELETE_REPARSE_POINT with STATUS_INVALID_PARAMETER when an output buffer is passed
        { { MAJOR, L"filesystem-delete-reparse-point",          STATUS_SUCCESS                }, FSCTL_DELETE_REPARSE_POINT,          0u,                 true  },
        { { MAJOR, L"filesystem-create-or-get-object-id",       STATUS_SUCCESS                }, FSCTL_CREATE_OR_GET_OBJECT_ID,       1024u,              false },
        { { MAJOR, L"filesystem-set-sparse",                    STATUS_SUCCESS                }, FSCTL_SET_SPARSE,                    1024u,              false },
        { { MAJOR, L"filesystem-set-zero-data",                 STATUS_SUCCESS                }, FSCTL_SET_ZERO_DATA,                 1024u,              false },
        { { MAJOR, L"filesystem-query-allocated-ranges",        STATUS_SUCCESS                }, FSCTL_QUERY_ALLOCATED_RANGES,        1024u,              false },
        { { MAJOR, L"filesystem-read-file-usn-data",            STATUS_SUCCESS                }, FSCTL_READ_FILE_USN_DATA,            1024u,              false },
        // STATUS_ACCESS_DENIED is expected because NTFS refuses FSCTL_FILE_PREFETCH from a user-mode caller
        { { MAJOR, L"filesystem-file-prefetch",                 STATUS_ACCESS_DENIED          }, FSCTL_FILE_PREFETCH,                 1024u,              false },
        { { MAJOR, L"filesystem-query-persistent-volume-state", STATUS_SUCCESS                }, FSCTL_QUERY_PERSISTENT_VOLUME_STATE, 1024u,              false },
        // the output size is one FILESYSTEM_STATISTICS_EX because NTFS answers more than that per processor, so the status is STATUS_BUFFER_OVERFLOW whatever the processor count
        { { MAJOR, L"filesystem-get-statistics-ex",             STATUS_BUFFER_OVERFLOW        }, FSCTL_FILESYSTEM_GET_STATISTICS_EX,  STATISTICS_EX_SIZE, false },
        // the control code is invented because NTFS knows no METHOD_IN_DIRECT control code on a file
        { { MAJOR, L"filesystem-unknown-in-direct",             STATUS_INVALID_DEVICE_REQUEST }, UNKNOWN_IN_DIRECT_CODE,              16u,                false },
    };

    NTSTATUS Control(
        const test::Target& target,
        uint32_t fsControlCode,
        std::span<const std::byte> inputData,
        uint32_t outputSize
    ) {
        // the output buffer is filled with a nonzero byte because a METHOD_IN_DIRECT control code sends it as a second input and zeros would not show that the filter copied it
        constexpr std::byte OUTPUT_FILL{ 0x6Du };
        std::vector<std::byte> inputBuffer(inputData.begin(), inputData.end());
        std::vector<std::byte> outputBuffer(outputSize, OUTPUT_FILL);
        IO_STATUS_BLOCK ioStatus{};

        return NtFsControlFile(target.Get(), nullptr, nullptr, nullptr, &ioStatus, static_cast<ULONG>(fsControlCode), inputBuffer.data(), static_cast<ULONG>(inputBuffer.size()), outputBuffer.data(), static_cast<ULONG>(outputBuffer.size()));
    }


    // the range count is 35 because the filter holds 546 bytes of an output at 16 bytes per range, so the answer is cut behind range 34
    constexpr uint32_t ALLOCATED_RANGE_COUNT = 35u;
    // the stride is 128K because NTFS allocates 64K for a write to a sparse file, so the other 64K of the stride stays a hole and the ranges do not merge
    constexpr LONGLONG ALLOCATED_RANGE_STRIDE_SIZE = 131072;

    NTSTATUS AllocateRanges(const test::Target& target) {
        constexpr std::byte FILL{ 0x4Du };

        for (uint32_t i = 0u; i < ALLOCATED_RANGE_COUNT; i++) {
            std::byte buffer = FILL;
            LARGE_INTEGER byteOffset{};
            byteOffset.QuadPart = static_cast<LONGLONG>(i) * ALLOCATED_RANGE_STRIDE_SIZE;

            IO_STATUS_BLOCK ioStatus{};
            const NTSTATUS status = NtWriteFile(target.Get(), nullptr, nullptr, nullptr, &ioStatus, &buffer, static_cast<ULONG>(sizeof(buffer)), &byteOffset, nullptr);

            if (!NT_SUCCESS(status)) return status;

        }

        return STATUS_SUCCESS;
    }


    NTSTATUS PrepareTarget(const test::Target& target, uint32_t fsControlCode) {

        switch (fsControlCode) {

            case FSCTL_QUERY_ALLOCATED_RANGES: {
                // the input is empty because FSCTL_SET_SPARSE without an input sets the file sparse
                const NTSTATUS status = Control(target, FSCTL_SET_SPARSE, {}, 0u);

                if (!NT_SUCCESS(status)) return status;

                return AllocateRanges(target);
            }

            case FSCTL_GET_REPARSE_POINT:
            case FSCTL_DELETE_REPARSE_POINT: {
                const std::vector<std::byte> mountPoint = test::buffers::MakeMountPoint();

                return Control(target, FSCTL_SET_REPARSE_POINT, mountPoint, 0u);
            }

        }

        return STATUS_SUCCESS;
    }


    std::optional<std::vector<std::byte>> MakeInputBuffer(uint32_t fsControlCode) {

        switch (fsControlCode) {

            case FSCTL_GET_COMPRESSION:
            case FSCTL_FILESYSTEM_GET_STATISTICS:
            case FSCTL_GET_NTFS_VOLUME_DATA:
            case FSCTL_GET_REPARSE_POINT:
            case FSCTL_CREATE_OR_GET_OBJECT_ID:
            case FSCTL_FILESYSTEM_GET_STATISTICS_EX:

                return std::vector<std::byte>{};

            case FSCTL_SET_COMPRESSION: {
                constexpr USHORT COMPRESSION_FORMAT = COMPRESSION_FORMAT_DEFAULT;

                return test::buffers::MakeValue(COMPRESSION_FORMAT);
            }

            case FSCTL_SET_REPARSE_POINT:

                return test::buffers::MakeMountPoint();

            case FSCTL_DELETE_REPARSE_POINT:

                return test::buffers::MakeMountPointTag();

            case FSCTL_SET_SPARSE: {
                FILE_SET_SPARSE_BUFFER sparse{};
                sparse.SetSparse = TRUE;

                return test::buffers::MakeValue(sparse);
            }

            case FSCTL_SET_ZERO_DATA: {
                constexpr LONGLONG BEYOND_FINAL_ZERO = 16;
                FILE_ZERO_DATA_INFORMATION zeroData{};
                zeroData.BeyondFinalZero.QuadPart = BEYOND_FINAL_ZERO;

                return test::buffers::MakeValue(zeroData);
            }

            case FSCTL_QUERY_ALLOCATED_RANGES: {
                constexpr LONGLONG RANGE_SIZE = static_cast<LONGLONG>(ALLOCATED_RANGE_COUNT) * ALLOCATED_RANGE_STRIDE_SIZE;
                FILE_ALLOCATED_RANGE_BUFFER allocatedRange{};
                allocatedRange.Length.QuadPart = RANGE_SIZE;

                return test::buffers::MakeValue(allocatedRange);
            }

            case FSCTL_READ_FILE_USN_DATA: {
                // the minimum and the maximum version are both 3 because that leaves NTFS only a USN_RECORD_V3 to answer with
                constexpr USHORT MAJOR_VERSION = 3u;
                READ_FILE_USN_DATA readFileUsnData{};
                readFileUsnData.MinMajorVersion = MAJOR_VERSION;
                readFileUsnData.MaxMajorVersion = MAJOR_VERSION;

                return test::buffers::MakeValue(readFileUsnData);
            }

            case FSCTL_FILE_PREFETCH: {
                constexpr ULONG FILE_ID_COUNT = 1u;
                constexpr ULONGLONG FILE_ID = 0x4D4Du;
                FILE_PREFETCH_EX prefetch{};
                prefetch.Type = FILE_PREFETCH_TYPE_FOR_CREATE_EX;
                prefetch.Count = FILE_ID_COUNT;
                prefetch.Prefetch[0u] = FILE_ID;

                return test::buffers::MakeValue(prefetch);
            }

            case FSCTL_QUERY_PERSISTENT_VOLUME_STATE: {
                constexpr ULONG VERSION = 1u;
                FILE_FS_PERSISTENT_VOLUME_INFORMATION persistentVolumeState{};
                persistentVolumeState.FlagMask = PERSISTENT_VOLUME_STATE_SHORT_NAME_CREATION_DISABLED;
                persistentVolumeState.Version = VERSION;

                return test::buffers::MakeValue(persistentVolumeState);
            }

            case UNKNOWN_IN_DIRECT_CODE: {
                constexpr size_t INPUT_SIZE = 40u;
                constexpr std::byte FILL{ 0x4Du };

                return std::vector<std::byte>(INPUT_SIZE, FILL);
            }

        }

        return std::nullopt;
    }

}

namespace mimo {

    namespace test {

        namespace operations {

            namespace filesystem {

                void Run(std::wstring_view ntDirectory, Report& report) {

                    for (const Operation& operation : OPERATIONS) {
                        Target target{ ntDirectory, operation.description.name };
                        const NTSTATUS createStatus = target.Create(FILE_GENERIC_READ | FILE_GENERIC_WRITE, false, operation.directory);

                        if (!NT_SUCCESS(createStatus)) {
                            std::cerr << "Failed to create the target\n";
                            error::Display(RtlNtStatusToDosError(createStatus));
                            report.Print(operation.description, std::nullopt);

                            continue;
                        }

                        const NTSTATUS prepareStatus = PrepareTarget(target, operation.fsControlCode);

                        if (!NT_SUCCESS(prepareStatus)) {
                            std::cerr << "Failed to prepare the target\n";
                            error::Display(RtlNtStatusToDosError(prepareStatus));
                            report.Print(operation.description, std::nullopt);

                            continue;
                        }

                        const std::optional<std::vector<std::byte>> inputData = MakeInputBuffer(operation.fsControlCode);

                        if (!inputData.has_value()) {
                            std::cerr << "No payload for the control code\n";
                            report.Print(operation.description, std::nullopt);

                            continue;
                        }

                        const NTSTATUS controlStatus = Control(target, operation.fsControlCode, *inputData, operation.outputSize);
                        report.Print(operation.description, controlStatus);
                    }

                    return;
                }

            }

        }

    }

}
