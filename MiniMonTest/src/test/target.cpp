#include "target.h"

#include <Windows.h>
#include <winioctl.h>
#include <winternl.h>

#include <cstddef>
#include <cstring>
#include <format>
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

namespace {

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

}

namespace mimo {

    namespace test {

        Target::Target(std::wstring_view ntDirectory, std::wstring_view name) : path(std::format(L"{}\\{}", ntDirectory, name)) {}


        NTSTATUS Target::Create(
            ACCESS_MASK desiredAccess,
            bool asynchronous,
            bool directory
        ) {
            constexpr ULONG SHARE_ALL = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
            const ULONG typeOption = directory ? FILE_DIRECTORY_FILE : FILE_NON_DIRECTORY_FILE;
            const ULONG options = asynchronous ? typeOption : typeOption | FILE_SYNCHRONOUS_IO_NONALERT;
            UNICODE_STRING objectName{};
            objectName.Length = static_cast<USHORT>(this->path.size() * sizeof(wchar_t));
            objectName.MaximumLength = objectName.Length;
            objectName.Buffer = this->path.data();

            OBJECT_ATTRIBUTES objectAttributes{};
            InitializeObjectAttributes(&objectAttributes, &objectName, OBJ_CASE_INSENSITIVE, nullptr, nullptr);

            IO_STATUS_BLOCK ioStatus{};

            return NtCreateFile(this->file.Put(), desiredAccess | SYNCHRONIZE, &objectAttributes, &ioStatus, nullptr, FILE_ATTRIBUTE_NORMAL, SHARE_ALL, FILE_CREATE, options, nullptr, 0u);
        }


        NTSTATUS Target::SetMountPoint() const {
            std::vector<std::byte> buffer = MakeMountPointBuffer();
            IO_STATUS_BLOCK ioStatus{};

            return NtFsControlFile(this->file.Get(), nullptr, nullptr, nullptr, &ioStatus, FSCTL_SET_REPARSE_POINT, buffer.data(), static_cast<ULONG>(buffer.size()), nullptr, 0u);
        }


        HANDLE Target::Get() const {

            return this->file.Get();
        }


        std::wstring_view Target::GetPath() const {

            return this->path;
        }

    }

}
