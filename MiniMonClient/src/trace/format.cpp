#include "format.h"

#include "details.h"
#include "names.h"
#include "values.h"

#include "..\text.h"

#include "..\..\..\inc\protocol.h"

#include <Windows.h>
#undef WIN32_NO_STATUS
#include <ntstatus.h>
#include <winternl.h>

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

    constexpr std::array<std::wstring_view, Column::COLUMN_COUNT> MakeColumnLabels() {
        std::array<std::wstring_view, Column::COLUMN_COUNT> labels;

        labels[Column::SEQ_NUM]            = L"SeqNum";
        labels[Column::ALTITUDE]           = L"Altitude";
        labels[Column::OPERATION_ID]       = L"OperationId";
        labels[Column::TOP_LEVEL_IRP]      = L"TopLevelIrp";
        labels[Column::PRE_OP_TIME]        = L"PreOpTime";
        labels[Column::POST_OP_TIME]       = L"PostOpTime";
        labels[Column::PROCESS_ID]         = L"ProcessId";
        labels[Column::PROCESS_NAME]       = L"ProcessName";
        labels[Column::THREAD_ID]          = L"ThreadId";
        labels[Column::REQUESTOR_MODE]     = L"RequestorMode";
        labels[Column::IO_PRIORITY_HINT]   = L"IoPriorityHint";
        labels[Column::PRE_OP_IRQL]        = L"PreOpIrql";
        labels[Column::POST_OP_IRQL]       = L"PostOpIrql";
        labels[Column::OPR]                = L"Opr";
        labels[Column::MAJOR]              = L"Major";
        labels[Column::MINOR]              = L"Minor";
        labels[Column::NAME]               = L"Name";
        labels[Column::STATUS]             = L"Status";
        labels[Column::INFORMATION]        = L"Information";
        labels[Column::DETAILS]            = L"Details";
        labels[Column::IRP_FLAGS]          = L"IrpFlags";
        labels[Column::OPERATION_FLAGS]    = L"OperationFlags";
        labels[Column::DEV_OBJ]            = L"DevObj";
        labels[Column::FILE_OBJ]           = L"FileObj";
        labels[Column::ARG1]               = L"Arg1";
        labels[Column::ARG2]               = L"Arg2";
        labels[Column::ARG3]               = L"Arg3";
        labels[Column::ARG4]               = L"Arg4";
        labels[Column::ARG5]               = L"Arg5";
        labels[Column::ARG6]               = L"Arg6";
        labels[Column::REPARSE_TAG]        = L"ReparseTag";
        labels[Column::TRANSACTION]        = L"Transaction";
        labels[Column::TRANSACTION_SEQ]    = L"TransactionSeq";
        labels[Column::TRANSACTION_NOTIFY] = L"TransactionNotify";
        labels[Column::STACK_TRACE]        = L"StackTrace";

        return labels;
    }


    constexpr std::array<std::wstring_view, Column::COLUMN_COUNT> COLUMN_LABELS = MakeColumnLabels();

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


    std::wstring RenderName(const protocol::RecordData& data) {

        if (!data.fileObject) return L"[no file name]";

        if (data.pagingFile) return L"[name unavailable: paging file]";

        if (data.preOpIrql != PASSIVE_LEVEL) return L"[name unavailable: above passive level]";

        const std::wstring name = text::MarkTruncatedBeginning(text::Extract(data.name), data.truncated & protocol::TRUNCATED_NAME);

        if (data.normalizedNameStatus == STATUS_SUCCESS) return name;

        if (data.openedNameStatus == STATUS_SUCCESS) return std::format(L"{} [opened: normalize 0x{:08X}]", name, static_cast<uint32_t>(data.normalizedNameStatus));

        return std::format(L"[name unavailable: normalize 0x{:08X}, opened 0x{:08X}]", static_cast<uint32_t>(data.normalizedNameStatus), static_cast<uint32_t>(data.openedNameStatus));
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
                std::array<std::wstring, Column::COLUMN_COUNT> columns;

                columns[Column::SEQ_NUM]         = std::format(L"{:08X}", record.sequenceNumber);
                columns[Column::ALTITUDE]        = text::MarkTruncated(text::Extract(data.altitude), data.truncated & protocol::TRUNCATED_ALTITUDE);
                columns[Column::PRE_OP_TIME]     = values::RenderOperationTime(data.originatingTime);
                columns[Column::PROCESS_ID]      = std::format(L"{:X}", data.processId);
                columns[Column::PROCESS_NAME]    = text::MarkTruncatedBeginning(text::Extract(data.processName), data.truncated & protocol::TRUNCATED_PROCESS_NAME);
                columns[Column::THREAD_ID]       = std::format(L"{:X}", data.threadId);
                columns[Column::DEV_OBJ]         = values::RenderObjectId(data.deviceObject);
                columns[Column::TRANSACTION]     = values::RenderObjectId(data.transaction);
                columns[Column::TRANSACTION_SEQ] = data.transactionSequence ? std::format(L"{:08X}", data.transactionSequence) : std::wstring{};
                columns[Column::STACK_TRACE]     = RenderStackTrace(data);

                if (data.transactionNotify) {
                    columns[Column::OPR]                = L"TX";
                    columns[Column::TRANSACTION_NOTIFY] = names::RenderTransactionNotify(data.transactionNotify);
                }
                else {
                    columns[Column::REQUESTOR_MODE]   = names::RenderRequestorMode(data.requestorMode);
                    columns[Column::IO_PRIORITY_HINT] = names::RenderIoPriorityHint(data.ioPriorityHint);
                    columns[Column::PRE_OP_IRQL]      = names::RenderIrql(data.preOpIrql);
                    columns[Column::POST_OP_IRQL]     = names::RenderIrql(data.postOpIrql);
                    columns[Column::OPR]              = names::RenderOperationCategory(data.flags);
                    columns[Column::OPERATION_ID]     = std::format(L"{:016X}", data.callbackData);
                    columns[Column::TOP_LEVEL_IRP]    = values::RenderTopLevelIrp(data.topLevelIrp);
                    columns[Column::POST_OP_TIME]     = values::RenderOperationTime(data.completionTime);
                    columns[Column::MAJOR]            = names::RenderMajorFunction(data.callbackMajorId);
                    columns[Column::MINOR]            = names::RenderMinorFunction(data.callbackMajorId, data.callbackMinorId);
                    columns[Column::NAME]             = RenderName(data);
                    columns[Column::STATUS]           = names::RenderStatus(data.status);
                    columns[Column::INFORMATION]      = std::format(L"{:016X}", data.information);
                    columns[Column::DETAILS]          = details::Render(data);
                    columns[Column::IRP_FLAGS]        = std::format(L"{:08X}", data.irpFlags);
                    columns[Column::OPERATION_FLAGS]  = std::format(L"{:02X}", data.operationFlags);
                    columns[Column::FILE_OBJ]         = values::RenderObjectId(data.fileObject);
                    columns[Column::ARG1]             = std::format(L"{:016X}", data.parameters.others.argument1);
                    columns[Column::ARG2]             = std::format(L"{:016X}", data.parameters.others.argument2);
                    columns[Column::ARG3]             = std::format(L"{:016X}", data.parameters.others.argument3);
                    columns[Column::ARG4]             = std::format(L"{:016X}", data.parameters.others.argument4);
                    columns[Column::ARG5]             = std::format(L"{:016X}", data.parameters.others.argument5);
                    columns[Column::ARG6]             = std::format(L"{:016X}", static_cast<uint64_t>(data.parameters.others.argument6));
                    columns[Column::REPARSE_TAG]      = names::RenderReparseTag(data.reparseTag);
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
