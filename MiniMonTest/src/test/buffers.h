#pragma once

#include <cstddef>
#include <cstring>
#include <vector>

namespace mimo {

    namespace test {

        namespace buffers {

            template <typename T>
            std::vector<std::byte> MakeValue(const T& value) {
                std::vector<std::byte> buffer(sizeof(value));
                std::memcpy(buffer.data(), &value, sizeof(value));

                return buffer;
            }


            std::vector<std::byte> MakeMountPoint();

            std::vector<std::byte> MakeMountPointTag();

        }

    }

}
