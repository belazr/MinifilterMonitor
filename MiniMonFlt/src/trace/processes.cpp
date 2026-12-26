#include "processes.h"

#include <fltKernel.h>
#include <ntstrsafe.h>

namespace {

    constexpr ULONG IMAGE_NAME_WCHAR_COUNT = 256u;
    constexpr ULONG PROCESS_COUNT          = 256u;

    struct ProcessEntry {
        ULONGLONG startKey;
        USHORT nameSize;
        bool truncated;
        WCHAR name[IMAGE_NAME_WCHAR_COUNT];
    };

    KSPIN_LOCK ProcessTableLock;
    ProcessEntry ProcessTable[PROCESS_COUNT];
    ULONG StoredCount;
    ULONG NextEntry;

    ProcessEntry* FindEntry(_In_ ULONGLONG startKey) {

        for (ULONG i = 0u; i < StoredCount; i++) {

            if (ProcessTable[i].startKey == startKey) return &ProcessTable[i];

        }

        return nullptr;
    }


    NTSTATUS FormatStoredImageName(_In_ ULONGLONG startKey, _Inout_ UNICODE_STRING* pName) {
        NTSTATUS status = STATUS_NOT_FOUND;
        const ProcessEntry* pEntry = nullptr;
        USHORT size = 0u;
        KIRQL oldIrql{};

        KeAcquireSpinLock(&ProcessTableLock, &oldIrql);
        pEntry = FindEntry(startKey);

        if (!pEntry) goto done;

        size = pEntry->nameSize < pName->MaximumLength ? pEntry->nameSize : pName->MaximumLength;
        RtlCopyMemory(pName->Buffer, pEntry->name, size);
        pName->Length = size;
        status = pEntry->truncated || size < pEntry->nameSize ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;

    done:

        KeReleaseSpinLock(&ProcessTableLock, oldIrql);

        return status;
    }


    bool IsImageNameLocatable(_In_opt_ const FLT_CALLBACK_DATA* pData) {

        if (KeGetCurrentIrql() != PASSIVE_LEVEL) return false;

        if (!pData) return true;

        if (pData->Iopb->IrpFlags & IRP_PAGING_IO) return false;

        return !pData->Iopb->TargetFileObject || !FsRtlIsPagingFile(pData->Iopb->TargetFileObject);
    }


    NTSTATUS FormatLocatedImageName(_In_ PEPROCESS pProcess, _Inout_ UNICODE_STRING* pName) {
        UNICODE_STRING* pImageName = nullptr;
        NTSTATUS status = SeLocateProcessImageName(pProcess, &pImageName);

        if (!NT_SUCCESS(status)) return status;

        status = RtlUnicodeStringCopy(pName, pImageName);
        ExFreePool(pImageName);

        return status;
    }


    void InsertEntry(
        _In_ ULONGLONG startKey,
        _In_ const UNICODE_STRING* pName,
        _In_ bool truncated
    ) {
        KIRQL oldIrql{};
        KeAcquireSpinLock(&ProcessTableLock, &oldIrql);

        ProcessEntry* const pEntry = &ProcessTable[NextEntry];
        const USHORT size = pName->Length < sizeof(pEntry->name) ? pName->Length : static_cast<USHORT>(sizeof(pEntry->name));
        pEntry->startKey = startKey;
        RtlCopyMemory(pEntry->name, pName->Buffer, size);
        pEntry->nameSize = size;
        pEntry->truncated = truncated || size < pName->Length;
        NextEntry = (NextEntry + 1u) % PROCESS_COUNT;

        if (StoredCount < PROCESS_COUNT) {
            StoredCount++;
        }

        KeReleaseSpinLock(&ProcessTableLock, oldIrql);

        return;
    }

}

namespace mimo {

    namespace trace {

        namespace processes {

            __declspec(code_seg("INIT"))
            void Create() {
                KeInitializeSpinLock(&ProcessTableLock);

                return;
            }


            _Use_decl_annotations_
            NTSTATUS FormatName(const FLT_CALLBACK_DATA* pData, UNICODE_STRING* pName) {
                const PEPROCESS pProcess = IoThreadToProcess(PsGetCurrentThread());

                if (pProcess == PsInitialSystemProcess) return RtlUnicodeStringCopyString(pName, L"System");

                const ULONGLONG startKey = PsGetProcessStartKey(pProcess);
                NTSTATUS status = FormatStoredImageName(startKey, pName);

                if (status != STATUS_NOT_FOUND) return status;

                if (!IsImageNameLocatable(pData)) return status;

                status = FormatLocatedImageName(pProcess, pName);

                if (!NT_SUCCESS(status) && status != STATUS_BUFFER_OVERFLOW && status != STATUS_NOT_FOUND) return status;

                InsertEntry(startKey, pName, status == STATUS_BUFFER_OVERFLOW);

                return status;
            }

        }

    }

}
