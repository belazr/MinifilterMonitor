#include "name.h"

#include "..\memory.h"

#include <fltKernel.h>

namespace mimo {

    namespace trace {

        namespace name {

            _Use_decl_annotations_
            NTSTATUS FormatFileName(
                FLT_CALLBACK_DATA* pData,
                const FLT_RELATED_OBJECTS* pFltObjects,
                UNICODE_STRING* pName,
                NTSTATUS* pNormalizedStatus,
                NTSTATUS* pOpenedStatus
            ) {
                FLT_FILE_NAME_INFORMATION* pNormalizedInfo = nullptr;
                FLT_FILE_NAME_INFORMATION* pOpenedInfo = nullptr;
                NTSTATUS normalizedStatus = STATUS_UNSUCCESSFUL;
                NTSTATUS openedStatus = STATUS_UNSUCCESSFUL;
                NTSTATUS formatStatus = STATUS_UNSUCCESSFUL;

                if (KeGetCurrentIrql() != PASSIVE_LEVEL) goto done;

                if (!pFltObjects->FileObject) goto done;

                if (FsRtlIsPagingFile(pFltObjects->FileObject)) goto done;

                normalizedStatus = FltGetFileNameInformation(pData, FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_ALWAYS_ALLOW_CACHE_LOOKUP, &pNormalizedInfo);

                if (NT_SUCCESS(normalizedStatus)) {

                #if DBG

                    FLT_ASSERT(NT_SUCCESS(FltParseFileNameInformation(pNormalizedInfo)));

                #endif // DBG

                    formatStatus = memory::CopyStringEnd(pName, pNormalizedInfo->Name.Buffer, pNormalizedInfo->Name.Length);

                    goto done;
                }

                openedStatus = FltGetFileNameInformation(pData, FLT_FILE_NAME_OPENED | FLT_FILE_NAME_QUERY_ALWAYS_ALLOW_CACHE_LOOKUP, &pOpenedInfo);

                if (!NT_SUCCESS(openedStatus)) goto done;

                formatStatus = memory::CopyStringEnd(pName, pOpenedInfo->Name.Buffer, pOpenedInfo->Name.Length);

            done:

                if (pNormalizedInfo) {
                    FltReleaseFileNameInformation(pNormalizedInfo);
                }

                if (pOpenedInfo) {
                    FltReleaseFileNameInformation(pOpenedInfo);
                }

                *pNormalizedStatus = normalizedStatus;
                *pOpenedStatus = openedStatus;

                return formatStatus;
            }


            __declspec(code_seg("PAGE"))
            _Use_decl_annotations_
            NTSTATUS FormatTargetFileName(
                FLT_CALLBACK_DATA* pData,
                const FLT_RELATED_OBJECTS* pFltObjects,
                UNICODE_STRING* pName
            ) {
                PAGED_CODE();

                if (KeGetCurrentIrql() != PASSIVE_LEVEL) return STATUS_UNSUCCESSFUL;

                const void* const pInfoBuffer = pData->Iopb->Parameters.SetFileInformation.InfoBuffer;
                const ULONG bufferSize = pData->Iopb->Parameters.SetFileInformation.Length;

                if (!pInfoBuffer) return STATUS_INVALID_PARAMETER;

                HANDLE hRootDirectory = nullptr;
                const WCHAR* pFileName = nullptr;
                ULONG fileNameSize = 0u;
                ULONG fileNameOffset = 0u;

                switch (pData->Iopb->Parameters.SetFileInformation.FileInformationClass) {

                    case FileRenameInformation:
                    case FileRenameInformationBypassAccessCheck:
                    case FileRenameInformationEx:
                    case FileRenameInformationExBypassAccessCheck: {
                        const FILE_RENAME_INFORMATION* const pRenameInfo = static_cast<const FILE_RENAME_INFORMATION*>(pInfoBuffer);
                        hRootDirectory = pRenameInfo->RootDirectory;
                        pFileName = pRenameInfo->FileName;
                        fileNameSize = pRenameInfo->FileNameLength;
                        fileNameOffset = FIELD_OFFSET(FILE_RENAME_INFORMATION, FileName);

                        break;
                    }

                    case FileLinkInformation:
                    case FileLinkInformationBypassAccessCheck:
                    case FileLinkInformationEx:
                    case FileLinkInformationExBypassAccessCheck: {
                        const FILE_LINK_INFORMATION* const pLinkInfo = static_cast<const FILE_LINK_INFORMATION*>(pInfoBuffer);
                        hRootDirectory = pLinkInfo->RootDirectory;
                        pFileName = pLinkInfo->FileName;
                        fileNameSize = pLinkInfo->FileNameLength;
                        fileNameOffset = FIELD_OFFSET(FILE_LINK_INFORMATION, FileName);

                        break;
                    }

                    default:

                        return STATUS_INVALID_PARAMETER;

                }

                if (bufferSize < fileNameOffset || bufferSize - fileNameOffset < fileNameSize) return STATUS_INVALID_PARAMETER;

                FLT_FILE_NAME_INFORMATION* pTargetInfo = nullptr;

                if (!NT_SUCCESS(FltGetDestinationFileNameInformation(pFltObjects->Instance, pFltObjects->FileObject, hRootDirectory, const_cast<WCHAR*>(pFileName), fileNameSize, FLT_FILE_NAME_NORMALIZED | FLT_FILE_NAME_QUERY_DEFAULT, &pTargetInfo))) return memory::CopyStringEnd(pName, pFileName, fileNameSize);

                const NTSTATUS status = memory::CopyStringEnd(pName, pTargetInfo->Name.Buffer, pTargetInfo->Name.Length);
                FltReleaseFileNameInformation(pTargetInfo);

                return status;
            }

        }

    }

}
