#pragma once

#include <Windows.h>
#include <winternl.h>

#include <cstdint>
#include <optional>
#include <string_view>

namespace mimo {

    namespace test {

        struct Description {
            std::string_view major;
            std::wstring_view name;
            NTSTATUS expectedStatus;
        };

        class Report final {
        public:
            void Count(NTSTATUS expectedStatus, std::optional<NTSTATUS> returnedStatus);

            void Merge(const Report& other);

            void Print(const Description& description, std::optional<NTSTATUS> status);

            void PrintSummary() const;

            bool Succeeded() const;

        private:
            uint64_t operations = 0u;
            uint64_t notExecuted = 0u;
            uint64_t unexpected = 0u;
        };

    }

}
