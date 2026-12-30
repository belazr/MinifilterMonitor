#include "processes.h"

#include "..\memory.h"

#include <fltKernel.h>
#include <ntstrsafe.h>

using namespace mimo;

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
        KIRQL oldIrql{};

        KeAcquireSpinLock(&ProcessTableLock, &oldIrql);
        pEntry = FindEntry(startKey);

        if (!pEntry) goto done;

        status = memory::CopyStringEnd(pName, pEntry->name, pEntry->nameSize);

        if (pEntry->truncated) {
            status = STATUS_BUFFER_OVERFLOW;
        }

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

        // the name stays empty because SeLocateProcessImageName returns STATUS_NOT_FOUND for a process without an image name
        if (status == STATUS_NOT_FOUND) return STATUS_SUCCESS;

        if (!NT_SUCCESS(status)) return status;

        status = memory::CopyStringEnd(pName, pImageName->Buffer, pImageName->Length);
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
        UNICODE_STRING entryName{};
        RtlInitEmptyUnicodeString(&entryName, pEntry->name, static_cast<USHORT>(sizeof(pEntry->name)));
        const NTSTATUS status = memory::CopyStringEnd(&entryName, pName->Buffer, pName->Length);
        pEntry->startKey = startKey;
        pEntry->nameSize = entryName.Length;
        pEntry->truncated = truncated || status == STATUS_BUFFER_OVERFLOW;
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

                if (!NT_SUCCESS(status) && status != STATUS_BUFFER_OVERFLOW) return status;

                InsertEntry(startKey, pName, status == STATUS_BUFFER_OVERFLOW);

                return status;
            }

        }

    }

}
