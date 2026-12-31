#include "buffers.h"

#include <Windows.h>

#include <cstddef>
#include <cstring>
#include <string_view>
#include <vector>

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

}

namespace mimo {

    namespace test {

        namespace buffers {

            std::vector<std::byte> MakeMountPoint() {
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


            std::vector<std::byte> MakeMountPointTag() {
                constexpr size_t DATA_OFFSET = offsetof(REPARSE_DATA_BUFFER, MountPointReparseBuffer);
                REPARSE_DATA_BUFFER header{};
                header.ReparseTag = IO_REPARSE_TAG_MOUNT_POINT;

                std::vector<std::byte> buffer(DATA_OFFSET);
                std::memcpy(buffer.data(), &header, DATA_OFFSET);

                return buffer;
            }

        }

    }

}
