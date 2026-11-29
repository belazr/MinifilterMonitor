#pragma once

#include <cstdint>
#include <string_view>

namespace mimo {

    namespace test {

        namespace stress {

            bool Run(std::wstring_view ntDirectory, uint32_t seconds);

        }

    }

}
