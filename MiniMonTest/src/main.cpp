#include "test.h"

#include <Windows.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cwctype>
#include <ios>
#include <iostream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

using namespace mimo;

namespace {

    void ConfigureOutput() {
        SetConsoleOutputCP(CP_UTF8);
        std::cout.setf(std::ios::unitbuf);

        return;
    }


    bool IsSameName(std::wstring_view arg, std::wstring_view name) {

        return std::ranges::equal(arg, name, [](wchar_t left, wchar_t right) { return std::towlower(left) == std::towlower(right); });
    }


    std::optional<uint32_t> ParseSeconds(std::wstring_view arg) {
        constexpr size_t MAX_DIGIT_COUNT = 9u;

        if (arg.empty() || arg.size() > MAX_DIGIT_COUNT) return std::nullopt;

        uint32_t seconds = 0u;

        for (const wchar_t digit : arg) {

            if (digit < L'0' || digit > L'9') return std::nullopt;

            seconds = seconds * 10u + static_cast<uint32_t>(digit - L'0');
        }

        if (!seconds) return std::nullopt;

        return seconds;
    }


    struct Parameters {
        std::optional<std::wstring> directory;
        std::optional<uint32_t> stressSeconds;
        bool help = false;
    };

    std::optional<Parameters> ParseParameters(int argc, wchar_t* argv[]) {
        Parameters parameters;

        for (int i = 0; i < argc; i++) {
            const std::wstring_view arg = argv[i];

            if (IsSameName(arg, L"/?")) {

                if (parameters.help) return std::nullopt;

                parameters.help = true;

                continue;
            }

            if (IsSameName(arg, L"/d")) {

                if (parameters.directory.has_value()) return std::nullopt;

                if (i + 1 >= argc) return std::nullopt;

                i++;
                parameters.directory = argv[i];

                continue;
            }

            if (IsSameName(arg, L"/s")) {

                if (parameters.stressSeconds.has_value()) return std::nullopt;

                if (i + 1 >= argc) return std::nullopt;

                i++;
                parameters.stressSeconds = ParseSeconds(argv[i]);

                if (!parameters.stressSeconds.has_value()) return std::nullopt;

                continue;
            }

            return std::nullopt;
        }

        return parameters;
    }


    bool ValidateParameters(const Parameters& parameters) {

        if (parameters.help) return !parameters.directory.has_value() && !parameters.stressSeconds.has_value();

        return parameters.directory.has_value() && !parameters.directory->empty();
    }


    void PrintUsage(std::ostream& stream) {
        stream << "Usage: MiniMonTest /d <directory> [/s <seconds>]\n";
        stream << "       MiniMonTest /?\n";
        stream << "    /d <directory> runs the file operations in a work directory inside <directory>\n";
        stream << "    /s <seconds>   runs a stress test of the filter instead, query information requests for <seconds>\n";
        stream << "    /?             prints this usage\n";

        return;
    }

}

int wmain(int argc, wchar_t* argv[]) {
    ConfigureOutput();
    const std::optional<Parameters> parameters = ParseParameters(argc - 1, &argv[1u]);

    if (!parameters.has_value() || !ValidateParameters(*parameters)) {
        PrintUsage(std::cerr);

        return EXIT_FAILURE;
    }

    if (parameters->help) {
        PrintUsage(std::cout);

        return EXIT_SUCCESS;
    }

    return test::Run(*parameters->directory, parameters->stressSeconds) ? EXIT_SUCCESS : EXIT_FAILURE;
}
