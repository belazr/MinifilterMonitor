#include "stress.h"

#include "report.h"
#include "target.h"

#include "..\..\..\inc\kernel.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

#include <chrono>
#include <cstdint>
#include <format>
#include <future>
#include <optional>
#include <string_view>
#include <thread>
#include <vector>

extern "C" NTSYSAPI NTSTATUS NTAPI NtQueryInformationFile(
    HANDLE hFile,
    IO_STATUS_BLOCK* pIoStatus,
    void* pBuffer,
    ULONG bufferSize,
    ULONG infoClass
);

using namespace mimo;

namespace {

    NTSTATUS Query(const test::Target& target) {
        FILE_BASIC_INFO basic{};
        IO_STATUS_BLOCK ioStatus{};

        return NtQueryInformationFile(target.Get(), &ioStatus, &basic, static_cast<ULONG>(sizeof(basic)), static_cast<ULONG>(kernel::FileBasicInformation));
    }


    constexpr std::wstring_view NAME   = L"stress-query-info-basic";
    constexpr NTSTATUS EXPECTED_STATUS = STATUS_SUCCESS;

    test::Report RepeatQuery(
        std::wstring_view ntDirectory,
        uint32_t index,
        uint32_t seconds
    ) {
        test::Report report;
        test::Target target{ ntDirectory, std::format(L"{}-{}", NAME, index) };
        const NTSTATUS createStatus = target.Create(FILE_GENERIC_READ);

        if (!NT_SUCCESS(createStatus)) {
            report.Count(EXPECTED_STATUS, std::nullopt);

            return report;
        }

        const std::chrono::steady_clock::time_point end = std::chrono::steady_clock::now() + std::chrono::seconds{ seconds };

        while (std::chrono::steady_clock::now() < end) {
            const NTSTATUS queryStatus = Query(target);
            report.Count(EXPECTED_STATUS, queryStatus);
        }

        return report;
    }

}

namespace mimo {

    namespace test {

        namespace stress {

            bool Run(std::wstring_view ntDirectory, uint32_t seconds) {
                const uint32_t processorCount = std::thread::hardware_concurrency();
                const uint32_t workerCount = processorCount > 1u ? processorCount - 1u : 1u;
                std::vector<std::future<Report>> workers;

                for (uint32_t i = 1u; i <= workerCount; i++) {
                    workers.push_back(std::async(std::launch::async, [ntDirectory, i, seconds]() noexcept { return RepeatQuery(ntDirectory, i, seconds); }));
                }

                Report report;

                for (std::future<Report>& worker : workers) {
                    report.Merge(worker.get());
                }

                report.PrintSummary();

                return report.Succeeded();
            }

        }

    }

}
