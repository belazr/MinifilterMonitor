#include "stress.h"

#include "report.h"
#include "target.h"

#include "..\error.h"
#include "..\test.h"

#include "..\..\..\inc\kernel.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string_view>

extern "C" NTSYSAPI NTSTATUS NTAPI NtQueryInformationFile(
    HANDLE hFile,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize,
    ULONG infoClass
);

using namespace mimo;

namespace {

    constexpr std::string_view MAJOR = "Query information";

    constexpr test::Description DESCRIPTION{ MAJOR, L"stress-query-info-basic", STATUS_SUCCESS };

    NTSTATUS Query(const test::Target& target) {
        FILE_BASIC_INFO basic{};
        IO_STATUS_BLOCK ioStatus{};

        return NtQueryInformationFile(target.Get(), &ioStatus, &basic, static_cast<ULONG>(sizeof(basic)), static_cast<ULONG>(kernel::FileBasicInformation));
    }

}

namespace mimo {

    namespace test {

        namespace stress {

            bool Run(std::wstring_view ntDirectory, uint32_t seconds) {
                Report report;
                Target target{ ntDirectory, DESCRIPTION.name };
                const NTSTATUS createStatus = target.Create(FILE_GENERIC_READ);

                if (!NT_SUCCESS(createStatus)) {
                    std::cerr << "Failed to create the target file\n";
                    error::Display(RtlNtStatusToDosError(createStatus));
                    report.Print(DESCRIPTION, std::nullopt);
                    report.PrintSummary();

                    return false;
                }

                const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::seconds{ seconds };

                while (std::chrono::steady_clock::now() < end) {
                    const NTSTATUS queryStatus = Query(target);
                    report.Count(DESCRIPTION.expectedStatus, queryStatus);
                }

                report.PrintSummary();

                return report.Succeeded();
            }

        }

    }

}
