#include "capture.h"

#include "modules.h"
#include "name.h"
#include "processes.h"
#include "supplement.h"

#include "..\driver.h"

#include "..\..\..\inc\protocol.h"

#include <fltKernel.h>

#include <stddef.h>

using namespace mimo;

#define MIRROR_ASSERT(mirrorMember, fltMember) static_assert( \
    offsetof(protocol::FltParameters, mirrorMember) == offsetof(FLT_PARAMETERS, fltMember) \
    && RTL_FIELD_SIZE(protocol::FltParameters, mirrorMember) == RTL_FIELD_SIZE(FLT_PARAMETERS, fltMember), \
    "protocol::FltParameters mirror drift: " #mirrorMember)

static_assert(sizeof(protocol::FltParameters) == sizeof(FLT_PARAMETERS), "protocol::FltParameters mirror drift");

MIRROR_ASSERT(create.securityContext, Create.SecurityContext);
MIRROR_ASSERT(create.options,         Create.Options);
MIRROR_ASSERT(create.fileAttributes,  Create.FileAttributes);
MIRROR_ASSERT(create.shareAccess,     Create.ShareAccess);
MIRROR_ASSERT(create.eaLength,        Create.EaLength);
MIRROR_ASSERT(create.eaBuffer,        Create.EaBuffer);
MIRROR_ASSERT(create.allocationSize,  Create.AllocationSize);

MIRROR_ASSERT(readWrite.length,     Read.Length);
MIRROR_ASSERT(readWrite.key,        Read.Key);
MIRROR_ASSERT(readWrite.byteOffset, Read.ByteOffset);
MIRROR_ASSERT(readWrite.buffer,     Read.ReadBuffer);
MIRROR_ASSERT(readWrite.mdlAddress, Read.MdlAddress);

static_assert(
    offsetof(FLT_PARAMETERS, Write.Length) == offsetof(FLT_PARAMETERS, Read.Length)
    && offsetof(FLT_PARAMETERS, Write.Key) == offsetof(FLT_PARAMETERS, Read.Key)
    && offsetof(FLT_PARAMETERS, Write.ByteOffset) == offsetof(FLT_PARAMETERS, Read.ByteOffset)
    && offsetof(FLT_PARAMETERS, Write.WriteBuffer) == offsetof(FLT_PARAMETERS, Read.ReadBuffer)
    && offsetof(FLT_PARAMETERS, Write.MdlAddress) == offsetof(FLT_PARAMETERS, Read.MdlAddress),
    "FLT_PARAMETERS Read and Write diverge: split protocol::FltParameters readWrite"
);

MIRROR_ASSERT(queryFileInformation.length,               QueryFileInformation.Length);
MIRROR_ASSERT(queryFileInformation.fileInformationClass, QueryFileInformation.FileInformationClass);
MIRROR_ASSERT(queryFileInformation.infoBuffer,           QueryFileInformation.InfoBuffer);

MIRROR_ASSERT(setFileInformation.length,                SetFileInformation.Length);
MIRROR_ASSERT(setFileInformation.fileInformationClass,  SetFileInformation.FileInformationClass);
MIRROR_ASSERT(setFileInformation.parentOfTarget,        SetFileInformation.ParentOfTarget);
MIRROR_ASSERT(setFileInformation.flags.replaceIfExists, SetFileInformation.ReplaceIfExists);
MIRROR_ASSERT(setFileInformation.flags.advanceOnly,     SetFileInformation.AdvanceOnly);
MIRROR_ASSERT(setFileInformation.clusterCount,          SetFileInformation.ClusterCount);
MIRROR_ASSERT(setFileInformation.deleteHandle,          SetFileInformation.DeleteHandle);
MIRROR_ASSERT(setFileInformation.infoBuffer,            SetFileInformation.InfoBuffer);

MIRROR_ASSERT(queryEa.length,       QueryEa.Length);
MIRROR_ASSERT(queryEa.eaList,       QueryEa.EaList);
MIRROR_ASSERT(queryEa.eaListLength, QueryEa.EaListLength);
MIRROR_ASSERT(queryEa.eaIndex,      QueryEa.EaIndex);
MIRROR_ASSERT(queryEa.eaBuffer,     QueryEa.EaBuffer);
MIRROR_ASSERT(queryEa.mdlAddress,   QueryEa.MdlAddress);

MIRROR_ASSERT(setEa.length,     SetEa.Length);
MIRROR_ASSERT(setEa.eaBuffer,   SetEa.EaBuffer);
MIRROR_ASSERT(setEa.mdlAddress, SetEa.MdlAddress);

MIRROR_ASSERT(volumeInformation.length,             QueryVolumeInformation.Length);
MIRROR_ASSERT(volumeInformation.fsInformationClass, QueryVolumeInformation.FsInformationClass);
MIRROR_ASSERT(volumeInformation.volumeBuffer,       QueryVolumeInformation.VolumeBuffer);

static_assert(
    offsetof(FLT_PARAMETERS, SetVolumeInformation.Length) == offsetof(FLT_PARAMETERS, QueryVolumeInformation.Length)
    && offsetof(FLT_PARAMETERS, SetVolumeInformation.FsInformationClass) == offsetof(FLT_PARAMETERS, QueryVolumeInformation.FsInformationClass)
    && offsetof(FLT_PARAMETERS, SetVolumeInformation.VolumeBuffer) == offsetof(FLT_PARAMETERS, QueryVolumeInformation.VolumeBuffer),
    "FLT_PARAMETERS QueryVolumeInformation and SetVolumeInformation diverge: split protocol::FltParameters volumeInformation"
);

MIRROR_ASSERT(queryDirectory.length,               DirectoryControl.QueryDirectory.Length);
MIRROR_ASSERT(queryDirectory.fileName,             DirectoryControl.QueryDirectory.FileName);
MIRROR_ASSERT(queryDirectory.fileInformationClass, DirectoryControl.QueryDirectory.FileInformationClass);
MIRROR_ASSERT(queryDirectory.fileIndex,            DirectoryControl.QueryDirectory.FileIndex);
MIRROR_ASSERT(queryDirectory.directoryBuffer,      DirectoryControl.QueryDirectory.DirectoryBuffer);
MIRROR_ASSERT(queryDirectory.mdlAddress,           DirectoryControl.QueryDirectory.MdlAddress);

MIRROR_ASSERT(notifyDirectory.length,                          DirectoryControl.NotifyDirectoryEx.Length);
MIRROR_ASSERT(notifyDirectory.completionFilter,                DirectoryControl.NotifyDirectoryEx.CompletionFilter);
MIRROR_ASSERT(notifyDirectory.directoryNotifyInformationClass, DirectoryControl.NotifyDirectoryEx.DirectoryNotifyInformationClass);
MIRROR_ASSERT(notifyDirectory.directoryBuffer,                 DirectoryControl.NotifyDirectoryEx.DirectoryBuffer);
MIRROR_ASSERT(notifyDirectory.mdlAddress,                      DirectoryControl.NotifyDirectoryEx.MdlAddress);

static_assert(
    offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectory.Length) == offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectoryEx.Length)
    && offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectory.CompletionFilter) == offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectoryEx.CompletionFilter)
    && offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectory.DirectoryBuffer) == offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectoryEx.DirectoryBuffer)
    && offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectory.MdlAddress) == offsetof(FLT_PARAMETERS, DirectoryControl.NotifyDirectoryEx.MdlAddress),
    "FLT_PARAMETERS NotifyDirectory and NotifyDirectoryEx diverge: split protocol::FltParameters notifyDirectory"
);

MIRROR_ASSERT(fileSystemControl.outputBufferLength, FileSystemControl.Neither.OutputBufferLength);
MIRROR_ASSERT(fileSystemControl.inputBufferLength,  FileSystemControl.Neither.InputBufferLength);
MIRROR_ASSERT(fileSystemControl.fsControlCode,      FileSystemControl.Neither.FsControlCode);
MIRROR_ASSERT(fileSystemControl.inputBuffer,        FileSystemControl.Neither.InputBuffer);
MIRROR_ASSERT(fileSystemControl.outputBuffer,       FileSystemControl.Neither.OutputBuffer);
MIRROR_ASSERT(fileSystemControl.outputMdlAddress,   FileSystemControl.Neither.OutputMdlAddress);

static_assert(
    offsetof(FLT_PARAMETERS, FileSystemControl.Common.OutputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Common.InputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Common.FsControlCode) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.FsControlCode),
    "FLT_PARAMETERS FileSystemControl.Common and FileSystemControl.Neither diverge: split protocol::FltParameters fileSystemControl"
);

static_assert(
    offsetof(FLT_PARAMETERS, FileSystemControl.Buffered.OutputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Buffered.InputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Buffered.FsControlCode) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.FsControlCode)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Buffered.SystemBuffer) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.InputBuffer),
    "FLT_PARAMETERS FileSystemControl.Buffered and FileSystemControl.Neither diverge: split protocol::FltParameters fileSystemControl"
);

static_assert(
    offsetof(FLT_PARAMETERS, FileSystemControl.Direct.OutputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Direct.InputBufferLength) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Direct.FsControlCode) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.FsControlCode)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Direct.InputSystemBuffer) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.InputBuffer)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Direct.OutputBuffer) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.OutputBuffer)
    && offsetof(FLT_PARAMETERS, FileSystemControl.Direct.OutputMdlAddress) == offsetof(FLT_PARAMETERS, FileSystemControl.Neither.OutputMdlAddress),
    "FLT_PARAMETERS FileSystemControl.Direct and FileSystemControl.Neither diverge: split protocol::FltParameters fileSystemControl"
);

MIRROR_ASSERT(deviceIoControl.outputBufferLength, DeviceIoControl.Neither.OutputBufferLength);
MIRROR_ASSERT(deviceIoControl.inputBufferLength,  DeviceIoControl.Neither.InputBufferLength);
MIRROR_ASSERT(deviceIoControl.ioControlCode,      DeviceIoControl.Neither.IoControlCode);
MIRROR_ASSERT(deviceIoControl.inputBuffer,        DeviceIoControl.Neither.InputBuffer);
MIRROR_ASSERT(deviceIoControl.outputBuffer,       DeviceIoControl.Neither.OutputBuffer);
MIRROR_ASSERT(deviceIoControl.outputMdlAddress,   DeviceIoControl.Neither.OutputMdlAddress);

static_assert(
    offsetof(FLT_PARAMETERS, DeviceIoControl.Common.OutputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Common.InputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Common.IoControlCode) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.IoControlCode),
    "FLT_PARAMETERS DeviceIoControl.Common and DeviceIoControl.Neither diverge: split protocol::FltParameters deviceIoControl"
);

static_assert(
    offsetof(FLT_PARAMETERS, DeviceIoControl.Buffered.OutputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Buffered.InputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Buffered.IoControlCode) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.IoControlCode)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Buffered.SystemBuffer) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBuffer),
    "FLT_PARAMETERS DeviceIoControl.Buffered and DeviceIoControl.Neither diverge: split protocol::FltParameters deviceIoControl"
);

static_assert(
    offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.OutputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.InputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.IoControlCode) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.IoControlCode)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.InputSystemBuffer) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBuffer)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.OutputBuffer) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBuffer)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.Direct.OutputMdlAddress) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputMdlAddress),
    "FLT_PARAMETERS DeviceIoControl.Direct and DeviceIoControl.Neither diverge: split protocol::FltParameters deviceIoControl"
);

static_assert(
    offsetof(FLT_PARAMETERS, DeviceIoControl.FastIo.OutputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.FastIo.InputBufferLength) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBufferLength)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.FastIo.IoControlCode) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.IoControlCode)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.FastIo.InputBuffer) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.InputBuffer)
    && offsetof(FLT_PARAMETERS, DeviceIoControl.FastIo.OutputBuffer) == offsetof(FLT_PARAMETERS, DeviceIoControl.Neither.OutputBuffer),
    "FLT_PARAMETERS DeviceIoControl.FastIo and DeviceIoControl.Neither diverge: split protocol::FltParameters deviceIoControl"
);

MIRROR_ASSERT(lockControl.length,          LockControl.Length);
MIRROR_ASSERT(lockControl.key,             LockControl.Key);
MIRROR_ASSERT(lockControl.byteOffset,      LockControl.ByteOffset);
MIRROR_ASSERT(lockControl.processId,       LockControl.ProcessId);
MIRROR_ASSERT(lockControl.failImmediately, LockControl.FailImmediately);
MIRROR_ASSERT(lockControl.exclusiveLock,   LockControl.ExclusiveLock);

MIRROR_ASSERT(querySecurity.securityInformation, QuerySecurity.SecurityInformation);
MIRROR_ASSERT(querySecurity.length,              QuerySecurity.Length);
MIRROR_ASSERT(querySecurity.securityBuffer,      QuerySecurity.SecurityBuffer);
MIRROR_ASSERT(querySecurity.mdlAddress,          QuerySecurity.MdlAddress);

MIRROR_ASSERT(setSecurity.securityInformation, SetSecurity.SecurityInformation);
MIRROR_ASSERT(setSecurity.securityDescriptor,  SetSecurity.SecurityDescriptor);

MIRROR_ASSERT(wmi.providerId, WMI.ProviderId);
MIRROR_ASSERT(wmi.dataPath,   WMI.DataPath);
MIRROR_ASSERT(wmi.bufferSize, WMI.BufferSize);
MIRROR_ASSERT(wmi.buffer,     WMI.Buffer);

MIRROR_ASSERT(queryQuota.length,        QueryQuota.Length);
MIRROR_ASSERT(queryQuota.startSid,      QueryQuota.StartSid);
MIRROR_ASSERT(queryQuota.sidList,       QueryQuota.SidList);
MIRROR_ASSERT(queryQuota.sidListLength, QueryQuota.SidListLength);
MIRROR_ASSERT(queryQuota.quotaBuffer,   QueryQuota.QuotaBuffer);
MIRROR_ASSERT(queryQuota.mdlAddress,    QueryQuota.MdlAddress);

MIRROR_ASSERT(setQuota.length,      SetQuota.Length);
MIRROR_ASSERT(setQuota.quotaBuffer, SetQuota.QuotaBuffer);
MIRROR_ASSERT(setQuota.mdlAddress,  SetQuota.MdlAddress);

MIRROR_ASSERT(pnp.queryDeviceRelations.type, Pnp.QueryDeviceRelations.Type);
MIRROR_ASSERT(pnp.usageNotification.inPath,  Pnp.UsageNotification.InPath);
MIRROR_ASSERT(pnp.usageNotification.type,    Pnp.UsageNotification.Type);

MIRROR_ASSERT(acquireForSectionSynchronization.syncType,             AcquireForSectionSynchronization.SyncType);
MIRROR_ASSERT(acquireForSectionSynchronization.pageProtection,       AcquireForSectionSynchronization.PageProtection);
MIRROR_ASSERT(acquireForSectionSynchronization.outputInformation,    AcquireForSectionSynchronization.OutputInformation);
MIRROR_ASSERT(acquireForSectionSynchronization.flags,                AcquireForSectionSynchronization.Flags);
MIRROR_ASSERT(acquireForSectionSynchronization.allocationAttributes, AcquireForSectionSynchronization.AllocationAttributes);

MIRROR_ASSERT(acquireForModifiedPageWriter.endingOffset,      AcquireForModifiedPageWriter.EndingOffset);
MIRROR_ASSERT(acquireForModifiedPageWriter.resourceToRelease, AcquireForModifiedPageWriter.ResourceToRelease);

MIRROR_ASSERT(releaseForModifiedPageWriter.resourceToRelease, ReleaseForModifiedPageWriter.ResourceToRelease);

MIRROR_ASSERT(queryOpen.irp,                  QueryOpen.Irp);
MIRROR_ASSERT(queryOpen.fileInformation,      QueryOpen.FileInformation);
MIRROR_ASSERT(queryOpen.length,               QueryOpen.Length);
MIRROR_ASSERT(queryOpen.fileInformationClass, QueryOpen.FileInformationClass);

MIRROR_ASSERT(fastIoCheckIfPossible.fileOffset,            FastIoCheckIfPossible.FileOffset);
MIRROR_ASSERT(fastIoCheckIfPossible.length,                FastIoCheckIfPossible.Length);
MIRROR_ASSERT(fastIoCheckIfPossible.lockKey,               FastIoCheckIfPossible.LockKey);
MIRROR_ASSERT(fastIoCheckIfPossible.checkForReadOperation, FastIoCheckIfPossible.CheckForReadOperation);

MIRROR_ASSERT(networkQueryOpen.irp,                NetworkQueryOpen.Irp);
MIRROR_ASSERT(networkQueryOpen.networkInformation, NetworkQueryOpen.NetworkInformation);

MIRROR_ASSERT(mdlReadWrite.fileOffset, MdlRead.FileOffset);
MIRROR_ASSERT(mdlReadWrite.length,     MdlRead.Length);
MIRROR_ASSERT(mdlReadWrite.key,        MdlRead.Key);
MIRROR_ASSERT(mdlReadWrite.mdlChain,   MdlRead.MdlChain);

static_assert(
    offsetof(FLT_PARAMETERS, PrepareMdlWrite.FileOffset) == offsetof(FLT_PARAMETERS, MdlRead.FileOffset)
    && offsetof(FLT_PARAMETERS, PrepareMdlWrite.Length) == offsetof(FLT_PARAMETERS, MdlRead.Length)
    && offsetof(FLT_PARAMETERS, PrepareMdlWrite.Key) == offsetof(FLT_PARAMETERS, MdlRead.Key)
    && offsetof(FLT_PARAMETERS, PrepareMdlWrite.MdlChain) == offsetof(FLT_PARAMETERS, MdlRead.MdlChain),
    "FLT_PARAMETERS MdlRead and PrepareMdlWrite diverge: split protocol::FltParameters mdlReadWrite"
);

MIRROR_ASSERT(mdlReadComplete.mdlChain, MdlReadComplete.MdlChain);

MIRROR_ASSERT(mdlWriteComplete.fileOffset, MdlWriteComplete.FileOffset);
MIRROR_ASSERT(mdlWriteComplete.mdlChain,   MdlWriteComplete.MdlChain);

MIRROR_ASSERT(mountVolume.deviceType, MountVolume.DeviceType);

static_assert(sizeof(driver::InstanceContext::altitude) == sizeof(protocol::RecordData::altitude), "driver::InstanceContext mirror drift: altitude");

namespace {

    void PopulateOriginRecordData(_Inout_ protocol::RecordData* pRecordData, _In_ const FLT_RELATED_OBJECTS* pFltObjects) {
        DEVICE_OBJECT* pDeviceObject = nullptr;
        const NTSTATUS status = FltGetDeviceObject(pFltObjects->Volume, &pDeviceObject);

        if (NT_SUCCESS(status)) {
            ObDereferenceObject(pDeviceObject);
        }
        else {
            pDeviceObject = nullptr;
        }

        pRecordData->deviceObject = reinterpret_cast<protocol::ObjectId>(pDeviceObject);
        pRecordData->fileObject   = reinterpret_cast<protocol::ObjectId>(pFltObjects->FileObject);
        pRecordData->transaction  = reinterpret_cast<protocol::ObjectId>(pFltObjects->Transaction);
        pRecordData->processId    = reinterpret_cast<protocol::ObjectId>(PsGetCurrentProcessId());
        pRecordData->threadId     = reinterpret_cast<protocol::ObjectId>(PsGetCurrentThreadId());

        PFLT_CONTEXT pFltContext = nullptr;

        if (pFltObjects->Instance && NT_SUCCESS(FltGetInstanceContext(pFltObjects->Instance, &pFltContext))) {
            const driver::InstanceContext* const pInstanceContext = static_cast<const driver::InstanceContext*>(pFltContext);

            RtlCopyMemory(pRecordData->altitude, pInstanceContext->altitude, sizeof(pRecordData->altitude));

            if (pInstanceContext->altitudeTruncated) {
                pRecordData->truncated |= protocol::TRUNCATED_ALTITUDE;
            }

            FltReleaseContext(pFltContext);
        }

        LARGE_INTEGER originatingTime{};
        KeQuerySystemTimePrecise(&originatingTime);
        pRecordData->originatingTime = originatingTime.QuadPart;

        return;
    }


    void PopulateProcessName(_Inout_ protocol::RecordData* pRecordData, _In_opt_ const FLT_CALLBACK_DATA* pData) {
        UNICODE_STRING processName{};
        RtlInitEmptyUnicodeString(&processName, pRecordData->processName, static_cast<USHORT>(sizeof(pRecordData->processName)));

        if (trace::processes::FormatName(pData, &processName) == STATUS_BUFFER_OVERFLOW) {
            pRecordData->truncated |= protocol::TRUNCATED_PROCESS_NAME;
        }

        return;
    }


    void CaptureStackTrace(
        _Out_writes_to_(capacity, *pCount) protocol::StackFrame* pFrames,
        _In_ ULONG capacity,
        _Out_ ULONG* pCount
    ) {
        constexpr ULONG STACK_TRACE_CAPTURE_COUNT = 16u;
        void* addresses[STACK_TRACE_CAPTURE_COUNT]{};
        const USHORT captured = RtlCaptureStackBackTrace(0u, static_cast<ULONG>(ARRAYSIZE(addresses)), addresses, nullptr);
        ULONG first = 0u;

        while (first < captured && trace::modules::IsOwnAddress(addresses[first])) {
            first++;
        }

        const ULONG remaining = captured - first;

        if (!remaining) {
            *pCount = 0u;

            return;
        }

        const ULONG count = remaining < capacity ? remaining : capacity;
        trace::modules::Resolve(&addresses[first], count, pFrames);
        *pCount = count;

        return;
    }


    void PopulateStackTrace(_Inout_ protocol::RecordData* pRecordData) {
        ULONG stackFrameCount = 0u;
        CaptureStackTrace(pRecordData->stackTrace, static_cast<ULONG>(ARRAYSIZE(pRecordData->stackTrace)), &stackFrameCount);
        pRecordData->stackFrameCount = static_cast<uint32_t>(stackFrameCount);

        return;
    }

}

namespace mimo {

    namespace trace {

        namespace capture {

            _Use_decl_annotations_
            void PopulatePreOperationRecordData(
                protocol::RecordData* pRecordData,
                FLT_CALLBACK_DATA* pData,
                const FLT_RELATED_OBJECTS* pFltObjects
            ) {
                PopulateOriginRecordData(pRecordData, pFltObjects);
                PopulateProcessName(pRecordData, pData);

                pRecordData->callbackMajorId = pData->Iopb->MajorFunction;
                pRecordData->callbackMinorId = pData->Iopb->MinorFunction;
                pRecordData->operationFlags  = pData->Iopb->OperationFlags;
                pRecordData->requestorMode   = static_cast<uint8_t>(pData->RequestorMode);
                pRecordData->ioPriorityHint  = static_cast<uint8_t>(FltGetIoPriorityHint(pData));
                pRecordData->preOpIrql       = static_cast<uint8_t>(KeGetCurrentIrql());
                pRecordData->irpFlags        = static_cast<uint32_t>(pData->Iopb->IrpFlags);
                pRecordData->flags           = static_cast<uint32_t>(pData->Flags);
                pRecordData->callbackData    = reinterpret_cast<protocol::ObjectId>(pData);
                pRecordData->topLevelIrp     = reinterpret_cast<protocol::ObjectId>(IoGetTopLevelIrp());
                pRecordData->pagingFile      = static_cast<uint8_t>(pFltObjects->FileObject && FsRtlIsPagingFile(pFltObjects->FileObject));

                RtlCopyMemory(&pRecordData->parameters, &pData->Iopb->Parameters, sizeof(pRecordData->parameters));

                UNICODE_STRING fileName{};
                RtlInitEmptyUnicodeString(&fileName, pRecordData->name, static_cast<USHORT>(sizeof(pRecordData->name)));

                NTSTATUS normalizedStatus = STATUS_UNSUCCESSFUL;
                NTSTATUS openedStatus = STATUS_UNSUCCESSFUL;

                if (name::FormatFileName(pData, pFltObjects, &fileName, &normalizedStatus, &openedStatus) == STATUS_BUFFER_OVERFLOW) {
                    pRecordData->truncated |= protocol::TRUNCATED_NAME;
                }

                pRecordData->normalizedNameStatus = static_cast<int32_t>(normalizedStatus);
                pRecordData->openedNameStatus = static_cast<int32_t>(openedStatus);

                if (pRecordData->pagingFile) return;

                PopulateStackTrace(pRecordData);
                supplement::PopulatePreOperation(&pRecordData->supplement, pData, pFltObjects);

                return;
            }


            _Use_decl_annotations_
            void PopulatePostOperationRecordData(
                protocol::RecordData* pRecordData,
                const FLT_CALLBACK_DATA* pData,
                ULONG transactionSequence
            ) {
                pRecordData->status              = static_cast<int32_t>(pData->IoStatus.Status);
                pRecordData->information         = pData->IoStatus.Information;
                pRecordData->transactionSequence = static_cast<uint32_t>(transactionSequence);
                pRecordData->postOpIrql          = static_cast<uint8_t>(KeGetCurrentIrql());

                if (pData->TagData) {
                    pRecordData->reparseTag = static_cast<uint32_t>(pData->TagData->FileTag);
                }

                LARGE_INTEGER completionTime{};
                KeQuerySystemTimePrecise(&completionTime);
                pRecordData->completionTime = completionTime.QuadPart;

                if (pRecordData->pagingFile) return;

                supplement::PopulatePostOperation(&pRecordData->supplement, pData);

                return;
            }


            _Use_decl_annotations_
            void PopulateTransactionEventRecordData(
                protocol::RecordData* pRecordData,
                const FLT_RELATED_OBJECTS* pFltObjects,
                ULONG notificationMask,
                ULONG transactionSequence
            ) {
                PopulateOriginRecordData(pRecordData, pFltObjects);
                PopulateProcessName(pRecordData, nullptr);
                PopulateStackTrace(pRecordData);

                pRecordData->transactionNotify = static_cast<uint32_t>(notificationMask);
                pRecordData->transactionSequence = static_cast<uint32_t>(transactionSequence);

                return;
            }

        }

    }

}
