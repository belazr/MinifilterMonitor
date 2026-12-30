#include "memory.h"

#include <fltKernel.h>

namespace {

    const void* MapMdl(
        _In_opt_ MDL* pMdl,
        _In_opt_ const void* pExpectedAddress,
        _Inout_ ULONG* pBufferSize
    ) {

        if (!pMdl) return nullptr;

        if (pExpectedAddress && MmGetMdlVirtualAddress(pMdl) != pExpectedAddress) return nullptr;

        const void* const pBuffer = MmGetSystemAddressForMdlSafe(pMdl, NormalPagePriority | MdlMappingNoExecute);

        if (!pBuffer) return nullptr;

        const ULONG mdlSize = MmGetMdlByteCount(pMdl);

        if (mdlSize < *pBufferSize) {
            *pBufferSize = mdlSize;
        }

        return pBuffer;
    }

}

namespace mimo {

    namespace memory {

        _Use_decl_annotations_
        bool IsRawBufferReadable(
            const FLT_CALLBACK_DATA* pData,
            const void* pRawBuffer,
            ULONG size,
            bool probed
        ) {

            if (KeGetCurrentIrql() >= DISPATCH_LEVEL) return false;

            if (!pRawBuffer) return false;

            if (reinterpret_cast<ULONG_PTR>(pRawBuffer) >= reinterpret_cast<ULONG_PTR>(MmSystemRangeStart)) return probed || pData->RequestorMode == KernelMode;

            if (!pData->Thread || IoThreadToProcess(pData->Thread) != PsGetCurrentProcess()) return false;

            __try {
                ProbeForRead(pRawBuffer, size, 1u);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) {

                return false;
            }

            return true;
        }


        _Use_decl_annotations_
        const void* GetReadableBuffer(
            const FLT_CALLBACK_DATA* pData,
            MDL* pMdl,
            const void* pRawBuffer,
            ULONG* pBufferSize,
            bool probed
        ) {

            // the completion wrote here, the parameter buffers are stale
            if (pData->Flags & FLTFL_CALLBACK_DATA_NEW_SYSTEM_BUFFER) {

                if (KeGetCurrentIrql() >= DISPATCH_LEVEL) return nullptr;

                const ULONG_PTR writtenSize = pData->IoStatus.Information;

                if (writtenSize < *pBufferSize) {
                    *pBufferSize = static_cast<ULONG>(writtenSize);
                }

                return FltGetNewSystemBufferAddress(const_cast<FLT_CALLBACK_DATA*>(pData));
            }

            const void* const pBuffer = MapMdl(pMdl, pRawBuffer, pBufferSize);

            if (pBuffer) return pBuffer;

            if (pRawBuffer && IsRawBufferReadable(pData, pRawBuffer, *pBufferSize, probed)) return pRawBuffer;

            return nullptr;
        }


        _Use_decl_annotations_
        bool CopyReadableBuffer(
            void* pBuffer,
            const void* pReadableBuffer,
            ULONG size
        ) {

            __try {
                RtlCopyMemory(pBuffer, pReadableBuffer, size);
            }
            __except (EXCEPTION_EXECUTE_HANDLER) {

                return false;
            }

            return true;
        }


        _Use_decl_annotations_
        NTSTATUS CopyStringEnd(
            UNICODE_STRING* pDestination,
            const WCHAR* pSource,
            ULONG sourceSize
        ) {
            const USHORT size = sourceSize < pDestination->MaximumLength ? static_cast<USHORT>(sourceSize) : pDestination->MaximumLength;
            RtlCopyMemory(pDestination->Buffer, pSource + (sourceSize - size) / sizeof(WCHAR), size);
            pDestination->Length = size;

            return size < sourceSize ? STATUS_BUFFER_OVERFLOW : STATUS_SUCCESS;
        }

    }

}
