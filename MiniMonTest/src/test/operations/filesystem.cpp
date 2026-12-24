#include "filesystem.h"

#include "..\buffer.h"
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
#include <cstring>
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


    struct REPARSE_DATA_BUFFER {
        ULONG ReparseTag;
        USHORT ReparseDataLength;
        USHORT Reserved;

        struct {
            USHORT SubstituteNameOffset;
            USHORT SubstituteNameLength;
            USHORT PrintNameOffset;
            USHORT PrintNameLength;
            WCHAR PathBuffer[1u];
        } MountPointReparseBuffer;
    };

    static_assert(offsetof(REPARSE_DATA_BUFFER, MountPointReparseBuffer.PathBuffer) == 16u, "REPARSE_DATA_BUFFER layout drift");

    std::vector<std::byte> MakeMountPointBuffer() {
        constexpr std::wstring_view SUBSTITUTE_NAME = L"\\??\\C:\\MiniMonTest.missing";
        constexpr std::wstring_view PRINT_NAME = L"C:\\MiniMonTest.missing";
        constexpr size_t DATA_OFFSET = offsetof(REPARSE_DATA_BUFFER, MountPointReparseBuffer);
        constexpr size_t NAME_OFFSET = offsetof(REPARSE_DATA_BUFFER, MountPointReparseBuffer.PathBuffer);
        constexpr size_t SUBSTITUTE_NAME_SIZE = SUBSTITUTE_NAME.size() * sizeof(wchar_t);
        constexpr size_t PRINT_NAME_OFFSET = SUBSTITUTE_NAME_SIZE + sizeof(wchar_t);
        constexpr size_t PRINT_NAME_SIZE = PRINT_NAME.size() * sizeof(wchar_t);
        constexpr size_t NAMES_SIZE = PRINT_NAME_OFFSET + PRINT_NAME_SIZE + sizeof(wchar_t);
        REPARSE_DATA_BUFFER header{};
        header.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;
        header.ReparseDataLength = static_cast<USHORT>(NAME_OFFSET - DATA_OFFSET + NAMES_SIZE);
        header.MountPointReparseBuffer.SubstituteNameLength = static_cast<USHORT>(SUBSTITUTE_NAME_SIZE);
        header.MountPointReparseBuffer.PrintNameOffset = static_cast<USHORT>(PRINT_NAME_OFFSET);
        header.MountPointReparseBuffer.PrintNameLength = static_cast<USHORT>(PRINT_NAME_SIZE);

        std::vector<std::byte> buffer(NAME_OFFSET + NAMES_SIZE);
        std::memcpy(buffer.data(), &header, NAME_OFFSET);
        std::memcpy(buffer.data() + NAME_OFFSET, SUBSTITUTE_NAME.data(), SUBSTITUTE_NAME_SIZE);
        std::memcpy(buffer.data() + NAME_OFFSET + PRINT_NAME_OFFSET, PRINT_NAME.data(), PRINT_NAME_SIZE);

        return buffer;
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
                const std::vector<std::byte> mountPoint = MakeMountPointBuffer();

                return Control(target, FSCTL_SET_REPARSE_POINT, mountPoint, 0u);
            }

        }

        return STATUS_SUCCESS;
    }


    std::vector<std::byte> MakeMountPointTagBuffer() {
        constexpr size_t DATA_OFFSET = offsetof(REPARSE_DATA_BUFFER, MountPointReparseBuffer);
        REPARSE_DATA_BUFFER header{};
        header.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;

        std::vector<std::byte> buffer(DATA_OFFSET);
        std::memcpy(buffer.data(), &header, DATA_OFFSET);

        return buffer;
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

                return test::MakeBuffer(COMPRESSION_FORMAT);
            }

            case FSCTL_SET_REPARSE_POINT:

                return MakeMountPointBuffer();

            case FSCTL_DELETE_REPARSE_POINT:

                return MakeMountPointTagBuffer();

            case FSCTL_SET_SPARSE: {
                FILE_SET_SPARSE_BUFFER sparse{};
                sparse.SetSparse = TRUE;

                return test::MakeBuffer(sparse);
            }

            case FSCTL_SET_ZERO_DATA: {
                constexpr LONGLONG BEYOND_FINAL_ZERO = 16;
                FILE_ZERO_DATA_INFORMATION zeroData{};
                zeroData.BeyondFinalZero.QuadPart = BEYOND_FINAL_ZERO;

                return test::MakeBuffer(zeroData);
            }

            case FSCTL_QUERY_ALLOCATED_RANGES: {
                constexpr LONGLONG RANGE_SIZE = static_cast<LONGLONG>(ALLOCATED_RANGE_COUNT) * ALLOCATED_RANGE_STRIDE_SIZE;
                FILE_ALLOCATED_RANGE_BUFFER allocatedRange{};
                allocatedRange.Length.QuadPart = RANGE_SIZE;

                return test::MakeBuffer(allocatedRange);
            }

            case FSCTL_READ_FILE_USN_DATA: {
                // the minimum and the maximum version are both 3 because that leaves NTFS only a USN_RECORD_V3 to answer with
                constexpr USHORT MAJOR_VERSION = 3u;
                READ_FILE_USN_DATA readFileUsnData{};
                readFileUsnData.MinMajorVersion = MAJOR_VERSION;
                readFileUsnData.MaxMajorVersion = MAJOR_VERSION;

                return test::MakeBuffer(readFileUsnData);
            }

            case FSCTL_FILE_PREFETCH: {
                constexpr ULONG FILE_ID_COUNT = 1u;
                constexpr ULONGLONG FILE_ID = 0x4D4Du;
                FILE_PREFETCH_EX prefetch{};
                prefetch.Type = FILE_PREFETCH_TYPE_FOR_CREATE_EX;
                prefetch.Count = FILE_ID_COUNT;
                prefetch.Prefetch[0u] = FILE_ID;

                return test::MakeBuffer(prefetch);
            }

            case FSCTL_QUERY_PERSISTENT_VOLUME_STATE: {
                constexpr ULONG VERSION = 1u;
                FILE_FS_PERSISTENT_VOLUME_INFORMATION persistentVolumeState{};
                persistentVolumeState.FlagMask = PERSISTENT_VOLUME_STATE_SHORT_NAME_CREATION_DISABLED;
                persistentVolumeState.Version = VERSION;

                return test::MakeBuffer(persistentVolumeState);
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
