#include "target.h"

#include <Windows.h>
#include <winioctl.h>
#include <winternl.h>

#include <cstddef>
#include <format>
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


        NTSTATUS Target::SetReparsePoint(std::span<const std::byte> reparseData) const {
            std::vector<std::byte> buffer(reparseData.begin(), reparseData.end());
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
