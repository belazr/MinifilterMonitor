#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace mimo {

    namespace test {

        bool Run(std::wstring_view directory, std::optional<uint32_t> stressSeconds);

    }

}
