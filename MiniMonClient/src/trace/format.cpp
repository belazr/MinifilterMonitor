#include "format.h"

#include "details.h"
#include "names.h"
#include "values.h"

#include "..\text.h"

#include "..\..\..\inc\protocol.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <format>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

using namespace mimo;

namespace {

    enum Column {
        SEQ_NUM, ALTITUDE, OPERATION_ID, TOP_LEVEL_IRP,
        PRE_OP_TIME, POST_OP_TIME, PROCESS_ID, PROCESS_NAME, THREAD_ID, REQUESTOR_MODE, IO_PRIORITY_HINT, PRE_OP_IRQL, POST_OP_IRQL, OPR, MAJOR, MINOR, NAME, STATUS, INFORMATION,
        DETAILS, IRP_FLAGS, OPERATION_FLAGS, DEV_OBJ, FILE_OBJ, ARG1, ARG2, ARG3, ARG4, ARG5, ARG6, REPARSE_TAG,
        TRANSACTION, TRANSACTION_SEQ, TRANSACTION_NOTIFY,
        STACK_TRACE, COLUMN_COUNT
    };

    constexpr std::array<std::wstring_view, COLUMN_COUNT> MakeColumnLabels() {
        std::array<std::wstring_view, COLUMN_COUNT> labels;

        labels[SEQ_NUM]            = L"SeqNum";
        labels[ALTITUDE]           = L"Altitude";
        labels[OPERATION_ID]       = L"OperationId";
        labels[TOP_LEVEL_IRP]      = L"TopLevelIrp";
        labels[PRE_OP_TIME]        = L"PreOpTime";
        labels[POST_OP_TIME]       = L"PostOpTime";
        labels[PROCESS_ID]         = L"ProcessId";
        labels[PROCESS_NAME]       = L"ProcessName";
        labels[THREAD_ID]          = L"ThreadId";
        labels[REQUESTOR_MODE]     = L"RequestorMode";
        labels[IO_PRIORITY_HINT]   = L"IoPriorityHint";
        labels[PRE_OP_IRQL]        = L"PreOpIrql";
        labels[POST_OP_IRQL]       = L"PostOpIrql";
        labels[OPR]                = L"Opr";
        labels[MAJOR]              = L"Major";
        labels[MINOR]              = L"Minor";
        labels[NAME]               = L"Name";
        labels[STATUS]             = L"Status";
        labels[INFORMATION]        = L"Information";
        labels[DETAILS]            = L"Details";
        labels[IRP_FLAGS]          = L"IrpFlags";
        labels[OPERATION_FLAGS]    = L"OperationFlags";
        labels[DEV_OBJ]            = L"DevObj";
        labels[FILE_OBJ]           = L"FileObj";
        labels[ARG1]               = L"Arg1";
        labels[ARG2]               = L"Arg2";
        labels[ARG3]               = L"Arg3";
        labels[ARG4]               = L"Arg4";
        labels[ARG5]               = L"Arg5";
        labels[ARG6]               = L"Arg6";
        labels[REPARSE_TAG]        = L"ReparseTag";
        labels[TRANSACTION]        = L"Transaction";
        labels[TRANSACTION_SEQ]    = L"TransactionSeq";
        labels[TRANSACTION_NOTIFY] = L"TransactionNotify";
        labels[STACK_TRACE]        = L"StackTrace";

        return labels;
    }


    constexpr std::array<std::wstring_view, COLUMN_COUNT> COLUMN_LABELS = MakeColumnLabels();

    constexpr bool AllColumnsLabeled() {

        for (const std::wstring_view label : COLUMN_LABELS) {

            if (label.empty()) return false;

        }

        return true;
    }


    static_assert(AllColumnsLabeled(), "every Column needs a header label in COLUMN_LABELS");

    std::wstring RenderStackTrace(const protocol::RecordData& data) {
        const uint32_t count = data.stackFrameCount < std::size(data.stackTrace) ? data.stackFrameCount : std::size(data.stackTrace);

        if (!count) return {};

        std::wstring result;

        for (uint32_t i = 0u; i < count; i++) {
            const std::wstring_view moduleName = text::Extract(data.stackTrace[i].moduleName);

            if (!moduleName.empty()) {
                result.append(moduleName);
                result.push_back(L'+');
            }

            result.append(std::format(L"{:X}", data.stackTrace[i].offset));
            result.push_back(L'|');
        }

        result.resize(result.size() - 1u);

        return result;
    }


    constexpr bool IsControlCharacter(wchar_t character) {
        return character < L' ' || (character >= L'\x7F' && character <= L'\x9F');
    }


    constexpr bool NeedsEscaping(wchar_t character) {
        return character == L'"' || character == L';' || IsControlCharacter(character);
    }


    void EscapeCsvField(std::wstring& value) {

        if (std::ranges::none_of(value, NeedsEscaping)) return;

        const bool quoted = value.find_first_of(LR"(";)") != std::wstring::npos;
        std::wstring escaped;

        if (quoted) {
            escaped.push_back(L'"');
        }

        for (const wchar_t character : value) {

            if (character == L'"') {
                escaped.append(LR"("")");
            }
            else if (IsControlCharacter(character)) {
                escaped.append(std::format(LR"(\x{:02X})", static_cast<uint16_t>(character)));
            }
            else {
                escaped.push_back(character);
            }

        }

        if (quoted) {
            escaped.push_back(L'"');
        }

        value = std::move(escaped);

        return;
    }

}

namespace mimo {

    namespace trace {

        namespace format {

            std::wstring GetHeader() {
                std::wstring header;

                for (const std::wstring_view label : COLUMN_LABELS) {
                    header.append(label);
                    header.push_back(L';');
                }

                header.back() = L'\n';

                return header;
            }


            std::wstring Render(const protocol::Record& record) {
                constexpr size_t LINE_WCHAR_COUNT = 1024u;
                const protocol::RecordData& data = record.data;
                std::array<std::wstring, COLUMN_COUNT> columns;

                columns[SEQ_NUM]         = std::format(L"{:08X}", record.sequenceNumber);
                columns[ALTITUDE]        = text::MarkTruncated(text::Extract(data.altitude), data.truncated & protocol::TRUNCATED_ALTITUDE);
                columns[PRE_OP_TIME]     = values::RenderOperationTime(data.originatingTime);
                columns[PROCESS_ID]      = std::format(L"{:X}", data.processId);
                columns[PROCESS_NAME]    = text::MarkTruncated(text::Extract(data.processName), data.truncated & protocol::TRUNCATED_PROCESS_NAME);
                columns[THREAD_ID]       = std::format(L"{:X}", data.threadId);
                columns[DEV_OBJ]         = values::RenderObjectId(data.deviceObject);
                columns[TRANSACTION]     = values::RenderObjectId(data.transaction);
                columns[TRANSACTION_SEQ] = data.transactionSequence ? std::format(L"{:08X}", data.transactionSequence) : std::wstring{};
                columns[STACK_TRACE]     = RenderStackTrace(data);

                if (data.transactionNotify) {
                    columns[OPR]                = L"TX";
                    columns[TRANSACTION_NOTIFY] = names::RenderTransactionNotify(data.transactionNotify);
                }
                else {
                    columns[REQUESTOR_MODE]   = names::RenderRequestorMode(data.requestorMode);
                    columns[IO_PRIORITY_HINT] = names::RenderIoPriorityHint(data.ioPriorityHint);
                    columns[PRE_OP_IRQL]      = names::RenderIrql(data.preOpIrql);
                    columns[POST_OP_IRQL]     = names::RenderIrql(data.postOpIrql);
                    columns[OPR]              = names::RenderOperationCategory(data.flags);
                    columns[OPERATION_ID]     = std::format(L"{:016X}", data.callbackData);
                    columns[TOP_LEVEL_IRP]    = values::RenderTopLevelIrp(data.topLevelIrp);
                    columns[POST_OP_TIME]     = values::RenderOperationTime(data.completionTime);
                    columns[MAJOR]            = names::RenderMajorFunction(data.callbackMajorId);
                    columns[MINOR]            = names::RenderMinorFunction(data.callbackMajorId, data.callbackMinorId);
                    columns[NAME]             = text::MarkTruncated(text::Extract(data.name), data.truncated & protocol::TRUNCATED_NAME);
                    columns[STATUS]           = names::RenderStatus(data.status);
                    columns[INFORMATION]      = std::format(L"{:016X}", data.information);
                    columns[DETAILS]          = details::Render(data);
                    columns[IRP_FLAGS]        = std::format(L"{:08X}", data.irpFlags);
                    columns[OPERATION_FLAGS]  = std::format(L"{:02X}", data.operationFlags);
                    columns[FILE_OBJ]         = values::RenderObjectId(data.fileObject);
                    columns[ARG1]             = std::format(L"{:016X}", data.parameters.others.argument1);
                    columns[ARG2]             = std::format(L"{:016X}", data.parameters.others.argument2);
                    columns[ARG3]             = std::format(L"{:016X}", data.parameters.others.argument3);
                    columns[ARG4]             = std::format(L"{:016X}", data.parameters.others.argument4);
                    columns[ARG5]             = std::format(L"{:016X}", data.parameters.others.argument5);
                    columns[ARG6]             = std::format(L"{:016X}", static_cast<uint64_t>(data.parameters.others.argument6));
                    columns[REPARSE_TAG]      = names::RenderReparseTag(data.reparseTag);
                }

                std::wstring line;
                line.reserve(LINE_WCHAR_COUNT);

                for (std::wstring& column : columns) {
                    EscapeCsvField(column);
                    line.append(column);
                    line.push_back(L';');
                }

                line.back() = L'\n';

                return line;
            }

        }

    }

}
