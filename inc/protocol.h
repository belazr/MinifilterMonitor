#pragma once

#include <stddef.h>

#ifdef _KERNEL_MODE

// kernel-mode CRT ships no <stdint.h>
using uint8_t  = unsigned __int8;
using uint16_t = unsigned __int16;
using uint32_t = unsigned __int32;
using uint64_t = unsigned __int64;
using int32_t  = __int32;
using int64_t  = __int64;

#else

#include <stdint.h>

#endif // _KERNEL_MODE

#define PORT_NAME L"\\MiniMonPort"

namespace mimo {

    namespace protocol {

        struct Version {
            uint16_t major;
            uint16_t minor;
            uint16_t patch;
        };

        static_assert(sizeof(Version) == 6u, "protocol::Version layout drift");

        inline constexpr Version MINIMON_VERSION{ 0u, 2u, 2u };

        using ObjectId = uint64_t;

        // platform-free mirror of the kernel's FLT_PARAMETERS, member layout pinned by the driver
        union FltParameters {
            // IRP_MJ_CREATE
            struct {
                uint64_t securityContext;
                uint32_t options;           // low 24 bits create options, high 8 bits disposition
                uint8_t reserved1[4u];
                uint16_t fileAttributes;
                uint16_t shareAccess;
                uint8_t reserved2[4u];
                uint32_t eaLength;
                uint8_t reserved3[4u];
                uint64_t eaBuffer;
                int64_t allocationSize;
            } create;

            // IRP_MJ_READ / IRP_MJ_WRITE
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t key;
                uint8_t reserved2[4u];
                int64_t byteOffset;
                uint64_t buffer;
                uint64_t mdlAddress;
            } readWrite;

            // IRP_MJ_QUERY_INFORMATION
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t fileInformationClass;
                uint8_t reserved2[4u];
                uint64_t infoBuffer;
            } queryFileInformation;

            // IRP_MJ_SET_INFORMATION
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t fileInformationClass;
                uint8_t reserved2[4u];
                uint64_t parentOfTarget;
                union {
                    struct {
                        uint8_t replaceIfExists;
                        uint8_t advanceOnly;
                    } flags;
                    uint32_t clusterCount;
                    uint64_t deleteHandle;
                };
                uint64_t infoBuffer;
            } setFileInformation;

            // IRP_MJ_QUERY_EA
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint64_t eaList;
                uint32_t eaListLength;
                uint8_t reserved2[4u];
                uint32_t eaIndex;
                uint8_t reserved3[4u];
                uint64_t eaBuffer;
                uint64_t mdlAddress;
            } queryEa;

            // IRP_MJ_SET_EA
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint64_t eaBuffer;
                uint64_t mdlAddress;
            } setEa;

            // IRP_MJ_QUERY_VOLUME_INFORMATION / IRP_MJ_SET_VOLUME_INFORMATION
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t fsInformationClass;
                uint8_t reserved2[4u];
                uint64_t volumeBuffer;
            } volumeInformation;

            // IRP_MJ_DIRECTORY_CONTROL / IRP_MN_QUERY_DIRECTORY
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint64_t fileName;
                uint32_t fileInformationClass;
                uint8_t reserved2[4u];
                uint32_t fileIndex;
                uint8_t reserved3[4u];
                uint64_t directoryBuffer;
                uint64_t mdlAddress;
            } queryDirectory;

            // IRP_MJ_DIRECTORY_CONTROL / IRP_MN_NOTIFY_CHANGE_DIRECTORY / IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t completionFilter;
                uint8_t reserved2[4u];
                uint32_t directoryNotifyInformationClass;   // IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX only
                uint8_t reserved3[12u];
                uint64_t directoryBuffer;
                uint64_t mdlAddress;
            } notifyDirectory;

            // IRP_MJ_FILE_SYSTEM_CONTROL / IRP_MN_USER_FS_REQUEST / IRP_MN_KERNEL_CALL
            struct {
                uint32_t outputBufferLength;
                uint8_t reserved1[4u];
                uint32_t inputBufferLength;
                uint8_t reserved2[4u];
                uint32_t fsControlCode;
                uint8_t reserved3[4u];
                uint64_t inputBuffer;       // METHOD_BUFFERED: shared input/output system buffer
                uint64_t outputBuffer;
                uint64_t outputMdlAddress;
            } fileSystemControl;

            // IRP_MJ_DEVICE_CONTROL / IRP_MJ_INTERNAL_DEVICE_CONTROL
            struct {
                uint32_t outputBufferLength;
                uint8_t reserved1[4u];
                uint32_t inputBufferLength;
                uint8_t reserved2[4u];
                uint32_t ioControlCode;
                uint8_t reserved3[4u];
                uint64_t inputBuffer;       // METHOD_BUFFERED: shared input/output system buffer
                uint64_t outputBuffer;
                uint64_t outputMdlAddress;
            } deviceIoControl;

            // IRP_MJ_LOCK_CONTROL
            struct {
                uint64_t length;            // PLARGE_INTEGER
                uint32_t key;
                uint8_t reserved1[4u];
                int64_t byteOffset;
                uint64_t processId;         // PEPROCESS, fast I/O only
                uint8_t failImmediately;    // fast I/O only (IRP operations carry SL_FAIL_IMMEDIATELY)
                uint8_t exclusiveLock;      // fast I/O only (IRP operations carry SL_EXCLUSIVE_LOCK)
            } lockControl;

            // IRP_MJ_QUERY_SECURITY
            struct {
                uint32_t securityInformation;
                uint8_t reserved1[4u];
                uint32_t length;
                uint8_t reserved2[4u];
                uint64_t securityBuffer;
                uint64_t mdlAddress;
            } querySecurity;

            // IRP_MJ_SET_SECURITY
            struct {
                uint32_t securityInformation;
                uint8_t reserved1[4u];
                uint64_t securityDescriptor;
            } setSecurity;

            // IRP_MJ_SYSTEM_CONTROL
            struct {
                uint64_t providerId;
                uint64_t dataPath;
                uint32_t bufferSize;
                uint8_t reserved1[4u];
                uint64_t buffer;
            } wmi;

            // IRP_MJ_QUERY_QUOTA
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint64_t startSid;
                uint64_t sidList;
                uint32_t sidListLength;
                uint8_t reserved2[4u];
                uint64_t quotaBuffer;
                uint64_t mdlAddress;
            } queryQuota;

            // IRP_MJ_SET_QUOTA
            struct {
                uint32_t length;
                uint8_t reserved1[4u];
                uint64_t quotaBuffer;
                uint64_t mdlAddress;
            } setQuota;

            // IRP_MJ_PNP / IRP_MN_QUERY_DEVICE_RELATIONS / IRP_MN_DEVICE_USAGE_NOTIFICATION
            union {
                struct {
                    uint32_t type;          // DEVICE_RELATION_TYPE
                } queryDeviceRelations;
                struct {
                    uint8_t inPath;
                    uint8_t reserved1[7u];
                    uint32_t type;          // DEVICE_USAGE_NOTIFICATION_TYPE
                } usageNotification;
            } pnp;

            // IRP_MJ_ACQUIRE_FOR_SECTION_SYNCHRONIZATION
            struct {
                uint32_t syncType;
                uint32_t pageProtection;
                uint64_t outputInformation;
                uint32_t flags;                   // FS_FILTER_SECTION_SYNC_IN_FLAG_* flags
                uint32_t allocationAttributes;    // SyncTypeCreateSection only
            } acquireForSectionSynchronization;

            // IRP_MJ_ACQUIRE_FOR_MOD_WRITE
            struct {
                uint64_t endingOffset;
                uint64_t resourceToRelease;
            } acquireForModifiedPageWriter;

            // IRP_MJ_RELEASE_FOR_MOD_WRITE
            struct {
                uint64_t resourceToRelease;
            } releaseForModifiedPageWriter;

            // IRP_MJ_QUERY_OPEN
            struct {
                uint64_t irp;
                uint64_t fileInformation;
                uint64_t length;    // PULONG
                uint32_t fileInformationClass;
            } queryOpen;

            // IRP_MJ_FAST_IO_CHECK_IF_POSSIBLE
            struct {
                int64_t fileOffset;
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t lockKey;
                uint8_t reserved2[4u];
                uint8_t checkForReadOperation;
            } fastIoCheckIfPossible;

            // IRP_MJ_NETWORK_QUERY_OPEN
            struct {
                uint64_t irp;
                uint64_t networkInformation;
            } networkQueryOpen;

            // IRP_MJ_MDL_READ / IRP_MJ_PREPARE_MDL_WRITE
            struct {
                int64_t fileOffset;
                uint32_t length;
                uint8_t reserved1[4u];
                uint32_t key;
                uint8_t reserved2[4u];
                uint64_t mdlChain;
            } mdlReadWrite;

            // IRP_MJ_MDL_READ_COMPLETE
            struct {
                uint64_t mdlChain;
            } mdlReadComplete;

            // IRP_MJ_MDL_WRITE_COMPLETE
            struct {
                int64_t fileOffset;
                uint64_t mdlChain;
            } mdlWriteComplete;

            // IRP_MJ_VOLUME_MOUNT
            struct {
                uint32_t deviceType;
            } mountVolume;

            struct {
                uint64_t argument1;
                uint64_t argument2;
                uint64_t argument3;
                uint64_t argument4;
                uint64_t argument5;
                int64_t argument6;
            } others;
        };

        static_assert(sizeof(FltParameters) == 48u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.options) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.fileAttributes) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.shareAccess) == 18u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.eaLength) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.eaBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, create.allocationSize) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, readWrite.key) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, readWrite.byteOffset) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, readWrite.buffer) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, readWrite.mdlAddress) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryFileInformation.fileInformationClass) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryFileInformation.infoBuffer) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.fileInformationClass) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.parentOfTarget) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.flags.replaceIfExists) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.flags.advanceOnly) == 25u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.clusterCount) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.deleteHandle) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setFileInformation.infoBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryEa.eaList) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryEa.eaListLength) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryEa.eaIndex) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryEa.eaBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryEa.mdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setEa.eaBuffer) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setEa.mdlAddress) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, volumeInformation.fsInformationClass) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, volumeInformation.volumeBuffer) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryDirectory.fileName) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryDirectory.fileInformationClass) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryDirectory.fileIndex) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryDirectory.directoryBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryDirectory.mdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, notifyDirectory.completionFilter) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, notifyDirectory.directoryNotifyInformationClass) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, notifyDirectory.directoryBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, notifyDirectory.mdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fileSystemControl.inputBufferLength) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fileSystemControl.fsControlCode) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fileSystemControl.inputBuffer) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fileSystemControl.outputBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fileSystemControl.outputMdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, deviceIoControl.inputBufferLength) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, deviceIoControl.ioControlCode) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, deviceIoControl.inputBuffer) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, deviceIoControl.outputBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, deviceIoControl.outputMdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, lockControl.key) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, lockControl.byteOffset) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, lockControl.processId) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, lockControl.failImmediately) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, lockControl.exclusiveLock) == 33u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, querySecurity.length) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, querySecurity.securityBuffer) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, querySecurity.mdlAddress) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setSecurity.securityDescriptor) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, wmi.dataPath) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, wmi.bufferSize) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, wmi.buffer) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryQuota.startSid) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryQuota.sidList) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryQuota.sidListLength) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryQuota.quotaBuffer) == 32u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryQuota.mdlAddress) == 40u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setQuota.quotaBuffer) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, setQuota.mdlAddress) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, pnp.usageNotification.type) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, acquireForSectionSynchronization.pageProtection) == 4u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, acquireForSectionSynchronization.outputInformation) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, acquireForSectionSynchronization.flags) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, acquireForSectionSynchronization.allocationAttributes) == 20u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, acquireForModifiedPageWriter.resourceToRelease) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryOpen.fileInformation) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryOpen.length) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, queryOpen.fileInformationClass) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fastIoCheckIfPossible.length) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fastIoCheckIfPossible.lockKey) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, fastIoCheckIfPossible.checkForReadOperation) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, networkQueryOpen.networkInformation) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, mdlReadWrite.length) == 8u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, mdlReadWrite.key) == 16u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, mdlReadWrite.mdlChain) == 24u, "protocol::FltParameters layout drift");
        static_assert(offsetof(FltParameters, mdlWriteComplete.mdlChain) == 8u, "protocol::FltParameters layout drift");

        inline constexpr uint32_t STACK_TRACE_FRAME_COUNT      = 8u;
        inline constexpr uint32_t STACK_FRAME_NAME_WCHAR_COUNT = 32u;

        struct StackFrame {
            wchar_t moduleName[STACK_FRAME_NAME_WCHAR_COUNT];
            uint64_t offset;
        };

        static_assert(sizeof(StackFrame) == 72u, "protocol::StackFrame layout drift");

        // per-operation supplements: data the parameters mirror cannot provide

        // supplements with an elastic capacity fill the union exactly
        // fixed-member-only supplements stay at their natural size
        inline constexpr uint32_t SUPPLEMENT_SIZE = 1104u;

        // IRP_MJ_CREATE

        // CreateSupplement::captured
        inline constexpr uint32_t CREATE_CAPTURED_DESIRED_ACCESS   = 0x00000001u;
        inline constexpr uint32_t CREATE_CAPTURED_IMPERSONATED_SID = 0x00000002u;
        inline constexpr uint32_t CREATE_TRUNCATED_ECP_TEXT        = 0x00000004u;
        inline constexpr uint32_t CREATE_CAPTURED_EA_BUFFER        = 0x00000008u;
        inline constexpr uint32_t CREATE_TRUNCATED_EA_BUFFER       = 0x00000010u;

        inline constexpr uint32_t CREATE_SID_SIZE             = 68u;    // SECURITY_MAX_SID_SIZE, pinned by the driver
        inline constexpr uint32_t CREATE_ECP_TEXT_WCHAR_COUNT = 256u;

        inline constexpr uint32_t CREATE_EA_BUFFER_SIZE = SUPPLEMENT_SIZE - 3u * sizeof(uint32_t) - CREATE_SID_SIZE - sizeof(wchar_t) * CREATE_ECP_TEXT_WCHAR_COUNT;

        struct CreateSupplement {
            uint32_t captured;
            uint32_t desiredAccess;
            uint32_t capturedEaBufferSize;
            uint8_t impersonatedSid[CREATE_SID_SIZE];
            uint8_t eaBuffer[CREATE_EA_BUFFER_SIZE];    // FILE_FULL_EA_INFORMATION entries
            wchar_t ecpText[CREATE_ECP_TEXT_WCHAR_COUNT];
        };

        static_assert(offsetof(CreateSupplement, impersonatedSid) == 12u, "protocol::CreateSupplement layout drift");
        static_assert(offsetof(CreateSupplement, eaBuffer) == 12u + CREATE_SID_SIZE, "protocol::CreateSupplement layout drift");
        static_assert(offsetof(CreateSupplement, ecpText) == 12u + CREATE_SID_SIZE + CREATE_EA_BUFFER_SIZE, "protocol::CreateSupplement layout drift");

        // IRP_MJ_READ / IRP_MJ_WRITE

        // ReadWriteSupplement::captured
        inline constexpr uint32_t READ_WRITE_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t READ_WRITE_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t READ_WRITE_PAYLOAD_SIZE = 32u;

        struct ReadWriteSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[READ_WRITE_PAYLOAD_SIZE];    // transferred data's leading bytes
        };

        static_assert(offsetof(ReadWriteSupplement, payload) == 8u, "protocol::ReadWriteSupplement layout drift");
        static_assert(sizeof(ReadWriteSupplement) == 40u, "protocol::ReadWriteSupplement layout drift");
        static_assert(sizeof(ReadWriteSupplement) <= SUPPLEMENT_SIZE, "protocol::ReadWriteSupplement exceeds the supplement union");

        // IRP_MJ_QUERY_INFORMATION / IRP_MJ_QUERY_OPEN / IRP_MJ_NETWORK_QUERY_OPEN

        // QueryInfoSupplement::captured
        inline constexpr uint32_t QUERY_INFO_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t QUERY_INFO_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t QUERY_INFO_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct QueryInfoSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[QUERY_INFO_PAYLOAD_SIZE];
        };

        static_assert(offsetof(QueryInfoSupplement, payload) == 8u, "protocol::QueryInfoSupplement layout drift");

        // IRP_MJ_SET_INFORMATION

        // SetInfoSupplement::captured
        inline constexpr uint32_t SET_INFO_CAPTURED_PAYLOAD      = 0x00000001u;
        inline constexpr uint32_t SET_INFO_CAPTURED_TARGET_NAME  = 0x00000002u;
        inline constexpr uint32_t SET_INFO_TRUNCATED_PAYLOAD     = 0x00000004u;
        inline constexpr uint32_t SET_INFO_TRUNCATED_TARGET_NAME = 0x00000008u;

        inline constexpr uint32_t SET_INFO_TARGET_NAME_WCHAR_COUNT = 256u;

        inline constexpr uint32_t SET_INFO_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t) - sizeof(wchar_t) * SET_INFO_TARGET_NAME_WCHAR_COUNT;

        struct SetInfoSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[SET_INFO_PAYLOAD_SIZE];
            wchar_t targetName[SET_INFO_TARGET_NAME_WCHAR_COUNT];    // cut at its beginning if SET_INFO_TRUNCATED_TARGET_NAME is set
        };

        static_assert(offsetof(SetInfoSupplement, payload) == 8u, "protocol::SetInfoSupplement layout drift");
        static_assert(offsetof(SetInfoSupplement, targetName) == 8u + SET_INFO_PAYLOAD_SIZE, "protocol::SetInfoSupplement layout drift");

        // IRP_MJ_QUERY_EA

        // QueryEaSupplement::captured
        inline constexpr uint32_t QUERY_EA_CAPTURED_LIST     = 0x00000001u;
        inline constexpr uint32_t QUERY_EA_CAPTURED_PAYLOAD  = 0x00000002u;
        inline constexpr uint32_t QUERY_EA_TRUNCATED_LIST    = 0x00000004u;
        inline constexpr uint32_t QUERY_EA_TRUNCATED_PAYLOAD = 0x00000008u;

        inline constexpr uint32_t QUERY_EA_LIST_SIZE    = 264u;
        inline constexpr uint32_t QUERY_EA_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 3u * sizeof(uint32_t) - QUERY_EA_LIST_SIZE;

        struct QueryEaSupplement {
            uint32_t captured;
            uint32_t capturedEaListSize;
            uint32_t capturedPayloadSize;
            uint8_t eaList[QUERY_EA_LIST_SIZE];        // FILE_GET_EA_INFORMATION entries, captured pre-operation
            uint8_t payload[QUERY_EA_PAYLOAD_SIZE];    // FILE_FULL_EA_INFORMATION entries, captured post-operation
        };

        static_assert(offsetof(QueryEaSupplement, eaList) == 12u, "protocol::QueryEaSupplement layout drift");
        static_assert(offsetof(QueryEaSupplement, payload) == 12u + QUERY_EA_LIST_SIZE, "protocol::QueryEaSupplement layout drift");

        // IRP_MJ_SET_EA

        // SetEaSupplement::captured
        inline constexpr uint32_t SET_EA_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t SET_EA_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t SET_EA_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct SetEaSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[SET_EA_PAYLOAD_SIZE];    // FILE_FULL_EA_INFORMATION entries
        };

        static_assert(offsetof(SetEaSupplement, payload) == 8u, "protocol::SetEaSupplement layout drift");

        // IRP_MJ_QUERY_VOLUME_INFORMATION / IRP_MJ_SET_VOLUME_INFORMATION

        // VolumeInfoSupplement::captured
        inline constexpr uint32_t VOLUME_INFO_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t VOLUME_INFO_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t VOLUME_INFO_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct VolumeInfoSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[VOLUME_INFO_PAYLOAD_SIZE];
        };

        static_assert(offsetof(VolumeInfoSupplement, payload) == 8u, "protocol::VolumeInfoSupplement layout drift");

        // IRP_MJ_DIRECTORY_CONTROL

        // QueryDirectorySupplement::captured
        inline constexpr uint32_t QUERY_DIRECTORY_CAPTURED_PAYLOAD    = 0x00000001u;
        inline constexpr uint32_t QUERY_DIRECTORY_CAPTURED_FILE_NAME  = 0x00000002u;
        inline constexpr uint32_t QUERY_DIRECTORY_TRUNCATED_PAYLOAD   = 0x00000004u;
        inline constexpr uint32_t QUERY_DIRECTORY_TRUNCATED_FILE_NAME = 0x00000008u;

        inline constexpr uint32_t QUERY_DIRECTORY_FILE_NAME_WCHAR_COUNT = 256u;

        inline constexpr uint32_t QUERY_DIRECTORY_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t) - sizeof(wchar_t) * QUERY_DIRECTORY_FILE_NAME_WCHAR_COUNT;

        struct QueryDirectorySupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[QUERY_DIRECTORY_PAYLOAD_SIZE];
            wchar_t fileName[QUERY_DIRECTORY_FILE_NAME_WCHAR_COUNT];
        };

        static_assert(offsetof(QueryDirectorySupplement, payload) == 8u, "protocol::QueryDirectorySupplement layout drift");
        static_assert(offsetof(QueryDirectorySupplement, fileName) == 8u + QUERY_DIRECTORY_PAYLOAD_SIZE, "protocol::QueryDirectorySupplement layout drift");

        // NotifyDirectorySupplement::captured
        inline constexpr uint32_t NOTIFY_DIRECTORY_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t NOTIFY_DIRECTORY_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t NOTIFY_DIRECTORY_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct NotifyDirectorySupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[NOTIFY_DIRECTORY_PAYLOAD_SIZE];
        };

        static_assert(offsetof(NotifyDirectorySupplement, payload) == 8u, "protocol::NotifyDirectorySupplement layout drift");

        // IRP_MJ_FILE_SYSTEM_CONTROL

        // FsControlSupplement::captured
        inline constexpr uint32_t FS_CONTROL_CAPTURED_INPUT   = 0x00000001u;
        inline constexpr uint32_t FS_CONTROL_CAPTURED_OUTPUT  = 0x00000002u;
        inline constexpr uint32_t FS_CONTROL_TRUNCATED_INPUT  = 0x00000004u;
        inline constexpr uint32_t FS_CONTROL_TRUNCATED_OUTPUT = 0x00000008u;

        inline constexpr uint32_t FS_CONTROL_INPUT_PAYLOAD_SIZE  = 546u;
        inline constexpr uint32_t FS_CONTROL_OUTPUT_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 3u * sizeof(uint32_t) - FS_CONTROL_INPUT_PAYLOAD_SIZE;

        struct FsControlSupplement {
            uint32_t captured;
            uint32_t capturedInputSize;
            uint32_t capturedOutputSize;
            uint8_t inputPayload[FS_CONTROL_INPUT_PAYLOAD_SIZE];
            uint8_t outputPayload[FS_CONTROL_OUTPUT_PAYLOAD_SIZE];    // METHOD_IN_DIRECT: second input buffer, captured pre-operation
        };

        static_assert(offsetof(FsControlSupplement, inputPayload) == 12u, "protocol::FsControlSupplement layout drift");
        static_assert(offsetof(FsControlSupplement, outputPayload) == 12u + FS_CONTROL_INPUT_PAYLOAD_SIZE, "protocol::FsControlSupplement layout drift");

        // IRP_MJ_DEVICE_CONTROL / IRP_MJ_INTERNAL_DEVICE_CONTROL

        // DeviceIoControlSupplement::captured
        inline constexpr uint32_t DEVICE_IO_CONTROL_CAPTURED_INPUT   = 0x00000001u;
        inline constexpr uint32_t DEVICE_IO_CONTROL_CAPTURED_OUTPUT  = 0x00000002u;
        inline constexpr uint32_t DEVICE_IO_CONTROL_TRUNCATED_INPUT  = 0x00000004u;
        inline constexpr uint32_t DEVICE_IO_CONTROL_TRUNCATED_OUTPUT = 0x00000008u;

        inline constexpr uint32_t DEVICE_IO_CONTROL_INPUT_PAYLOAD_SIZE  = 546u;
        inline constexpr uint32_t DEVICE_IO_CONTROL_OUTPUT_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 3u * sizeof(uint32_t) - DEVICE_IO_CONTROL_INPUT_PAYLOAD_SIZE;

        struct DeviceIoControlSupplement {
            uint32_t captured;
            uint32_t capturedInputSize;
            uint32_t capturedOutputSize;
            uint8_t inputPayload[DEVICE_IO_CONTROL_INPUT_PAYLOAD_SIZE];
            uint8_t outputPayload[DEVICE_IO_CONTROL_OUTPUT_PAYLOAD_SIZE];    // METHOD_IN_DIRECT: second input buffer, captured pre-operation
        };

        static_assert(offsetof(DeviceIoControlSupplement, inputPayload) == 12u, "protocol::DeviceIoControlSupplement layout drift");
        static_assert(offsetof(DeviceIoControlSupplement, outputPayload) == 12u + DEVICE_IO_CONTROL_INPUT_PAYLOAD_SIZE, "protocol::DeviceIoControlSupplement layout drift");

        // IRP_MJ_LOCK_CONTROL

        // LockControlSupplement::captured
        inline constexpr uint32_t LOCK_CONTROL_CAPTURED_LENGTH = 0x00000001u;

        struct LockControlSupplement {
            uint32_t captured;
            uint8_t reserved[4u];
            int64_t length;
        };

        static_assert(offsetof(LockControlSupplement, length) == 8u, "protocol::LockControlSupplement layout drift");
        static_assert(sizeof(LockControlSupplement) == 16u, "protocol::LockControlSupplement layout drift");
        static_assert(sizeof(LockControlSupplement) <= SUPPLEMENT_SIZE, "protocol::LockControlSupplement exceeds the supplement union");

        // IRP_MJ_QUERY_SECURITY / IRP_MJ_SET_SECURITY

        // SecuritySupplement::captured
        inline constexpr uint32_t SECURITY_CAPTURED_PAYLOAD = 0x00000001u;

        inline constexpr uint32_t SECURITY_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct SecuritySupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[SECURITY_PAYLOAD_SIZE];    // self-relative SECURITY_DESCRIPTOR, validated by the driver
        };

        static_assert(offsetof(SecuritySupplement, payload) == 8u, "protocol::SecuritySupplement layout drift");

        // IRP_MJ_SYSTEM_CONTROL

        // WmiSupplement::captured
        inline constexpr uint32_t WMI_CAPTURED_GUID = 0x00000001u;

        struct WmiSupplement {
            uint32_t captured;
            uint8_t guid[16u];    // data block GUID DataPath addresses, absent for the REGINFO minors
        };

        static_assert(offsetof(WmiSupplement, guid) == 4u, "protocol::WmiSupplement layout drift");
        static_assert(sizeof(WmiSupplement) == 20u, "protocol::WmiSupplement layout drift");
        static_assert(sizeof(WmiSupplement) <= SUPPLEMENT_SIZE, "protocol::WmiSupplement exceeds the supplement union");

        // IRP_MJ_QUERY_QUOTA

        // QueryQuotaSupplement::captured
        inline constexpr uint32_t QUERY_QUOTA_CAPTURED_SID_LIST  = 0x00000001u;
        inline constexpr uint32_t QUERY_QUOTA_CAPTURED_PAYLOAD   = 0x00000002u;
        inline constexpr uint32_t QUERY_QUOTA_TRUNCATED_SID_LIST = 0x00000004u;
        inline constexpr uint32_t QUERY_QUOTA_TRUNCATED_PAYLOAD  = 0x00000008u;

        inline constexpr uint32_t QUERY_QUOTA_SID_LIST_SIZE = 304u;
        inline constexpr uint32_t QUERY_QUOTA_PAYLOAD_SIZE  = SUPPLEMENT_SIZE - 3u * sizeof(uint32_t) - QUERY_QUOTA_SID_LIST_SIZE;

        struct QueryQuotaSupplement {
            uint32_t captured;
            uint32_t capturedSidListSize;
            uint32_t capturedPayloadSize;
            uint8_t sidList[QUERY_QUOTA_SID_LIST_SIZE];    // FILE_GET_QUOTA_INFORMATION entries, captured pre-operation
            uint8_t payload[QUERY_QUOTA_PAYLOAD_SIZE];     // FILE_QUOTA_INFORMATION entries, captured post-operation
        };

        static_assert(offsetof(QueryQuotaSupplement, sidList) == 12u, "protocol::QueryQuotaSupplement layout drift");
        static_assert(offsetof(QueryQuotaSupplement, payload) == 12u + QUERY_QUOTA_SID_LIST_SIZE, "protocol::QueryQuotaSupplement layout drift");

        // IRP_MJ_SET_QUOTA

        // SetQuotaSupplement::captured
        inline constexpr uint32_t SET_QUOTA_CAPTURED_PAYLOAD  = 0x00000001u;
        inline constexpr uint32_t SET_QUOTA_TRUNCATED_PAYLOAD = 0x00000002u;

        inline constexpr uint32_t SET_QUOTA_PAYLOAD_SIZE = SUPPLEMENT_SIZE - 2u * sizeof(uint32_t);

        struct SetQuotaSupplement {
            uint32_t captured;
            uint32_t capturedSize;
            uint8_t payload[SET_QUOTA_PAYLOAD_SIZE];    // FILE_QUOTA_INFORMATION entries
        };

        static_assert(offsetof(SetQuotaSupplement, payload) == 8u, "protocol::SetQuotaSupplement layout drift");

        // IRP_MJ_ACQUIRE_FOR_MOD_WRITE

        // ModWriteSupplement::captured
        inline constexpr uint32_t MOD_WRITE_CAPTURED_ENDING_OFFSET = 0x00000001u;
        inline constexpr uint32_t MOD_WRITE_CAPTURED_RESOURCE      = 0x00000002u;

        struct ModWriteSupplement {
            uint32_t captured;
            uint8_t reserved[4u];
            int64_t endingOffset;
            uint64_t resource;
        };

        static_assert(offsetof(ModWriteSupplement, endingOffset) == 8u, "protocol::ModWriteSupplement layout drift");
        static_assert(offsetof(ModWriteSupplement, resource) == 16u, "protocol::ModWriteSupplement layout drift");
        static_assert(sizeof(ModWriteSupplement) == 24u, "protocol::ModWriteSupplement layout drift");
        static_assert(sizeof(ModWriteSupplement) <= SUPPLEMENT_SIZE, "protocol::ModWriteSupplement exceeds the supplement union");

        // IRP_MJ_VOLUME_MOUNT

        // MountSupplement::captured
        inline constexpr uint32_t MOUNT_CAPTURED_VOLUME_NAME      = 0x00000001u;
        inline constexpr uint32_t MOUNT_CAPTURED_FILE_SYSTEM_TYPE = 0x00000002u;

        inline constexpr uint32_t MOUNT_VOLUME_NAME_WCHAR_COUNT = (SUPPLEMENT_SIZE - 2u * sizeof(uint32_t)) / sizeof(wchar_t);

        struct MountSupplement {
            uint32_t captured;
            uint32_t fileSystemType;                              // FLT_FILESYSTEM_TYPE
            wchar_t volumeName[MOUNT_VOLUME_NAME_WCHAR_COUNT];    // storage volume's device name, whole or absent
        };

        static_assert(offsetof(MountSupplement, volumeName) == 8u, "protocol::MountSupplement layout drift");

        union Supplement {
            CreateSupplement create;
            ReadWriteSupplement readWrite;
            QueryInfoSupplement queryInfo;
            SetInfoSupplement setInfo;
            QueryEaSupplement queryEa;
            SetEaSupplement setEa;
            VolumeInfoSupplement volumeInfo;
            QueryDirectorySupplement queryDirectory;
            NotifyDirectorySupplement notifyDirectory;
            FsControlSupplement fsControl;
            DeviceIoControlSupplement deviceIoControl;
            LockControlSupplement lockControl;
            SecuritySupplement security;
            WmiSupplement wmi;
            QueryQuotaSupplement queryQuota;
            SetQuotaSupplement setQuota;
            ModWriteSupplement modWrite;
            MountSupplement mount;
        };

        static_assert(sizeof(CreateSupplement) == SUPPLEMENT_SIZE, "protocol::CreateSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(QueryInfoSupplement) == SUPPLEMENT_SIZE, "protocol::QueryInfoSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(SetInfoSupplement) == SUPPLEMENT_SIZE, "protocol::SetInfoSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(QueryEaSupplement) == SUPPLEMENT_SIZE, "protocol::QueryEaSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(SetEaSupplement) == SUPPLEMENT_SIZE, "protocol::SetEaSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(VolumeInfoSupplement) == SUPPLEMENT_SIZE, "protocol::VolumeInfoSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(QueryDirectorySupplement) == SUPPLEMENT_SIZE, "protocol::QueryDirectorySupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(NotifyDirectorySupplement) == SUPPLEMENT_SIZE, "protocol::NotifyDirectorySupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(FsControlSupplement) == SUPPLEMENT_SIZE, "protocol::FsControlSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(DeviceIoControlSupplement) == SUPPLEMENT_SIZE, "protocol::DeviceIoControlSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(SecuritySupplement) == SUPPLEMENT_SIZE, "protocol::SecuritySupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(QueryQuotaSupplement) == SUPPLEMENT_SIZE, "protocol::QueryQuotaSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(SetQuotaSupplement) == SUPPLEMENT_SIZE, "protocol::SetQuotaSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(MountSupplement) == SUPPLEMENT_SIZE, "protocol::MountSupplement does not exactly fill the union: re-balance a capacity or SUPPLEMENT_SIZE");
        static_assert(sizeof(Supplement) == SUPPLEMENT_SIZE, "protocol::Supplement layout drift");

        // RecordData::truncated
        inline constexpr uint8_t TRUNCATED_NAME         = 0x01u;
        inline constexpr uint8_t TRUNCATED_ALTITUDE     = 0x02u;
        inline constexpr uint8_t TRUNCATED_PROCESS_NAME = 0x04u;

        inline constexpr uint32_t NAME_WCHAR_COUNT         = 512u;
        inline constexpr uint32_t ALTITUDE_WCHAR_COUNT     = 16u;
        inline constexpr uint32_t PROCESS_NAME_WCHAR_COUNT = 256u;

        struct RecordData {
            int64_t originatingTime;                            // 100 ns ticks since 1601
            int64_t completionTime;                             // 100 ns ticks since 1601
            ObjectId deviceObject;
            ObjectId fileObject;
            ObjectId transaction;
            ObjectId processId;
            ObjectId threadId;
            ObjectId callbackData;
            ObjectId topLevelIrp;
            uint64_t information;
            int32_t status;                                     // NTSTATUS
            uint32_t irpFlags;
            uint32_t flags;                                     // FLTFL_CALLBACK_DATA_* flags
            uint32_t reparseTag;                                // IO_REPARSE_TAG_* of a reparse-point hit, 0 if none
            uint8_t callbackMajorId;
            uint8_t callbackMinorId;
            uint8_t operationFlags;                             // IRP stack-location SL_* flags
            uint8_t truncated;
            uint8_t requestorMode;                              // KPROCESSOR_MODE
            uint8_t ioPriorityHint;
            uint8_t preOpIrql;
            uint8_t postOpIrql;
            uint32_t transactionNotify;                         // TRANSACTION_NOTIFY_* code, non-zero marks a transaction lifecycle event, not an operation
            uint32_t transactionSequence;                       // per-transaction id, 0 if the operation is not transacted
            FltParameters parameters;
            uint32_t stackFrameCount;
            uint8_t pagingFile;                                 // 1 if the file object is a paging file
            uint8_t reserved[3u];
            StackFrame stackTrace[STACK_TRACE_FRAME_COUNT];
            int32_t normalizedNameStatus;                       // NTSTATUS of the normalized name query, STATUS_UNSUCCESSFUL if the operation's name is not queried
            int32_t openedNameStatus;                           // NTSTATUS of the opened name query, which runs if the normalized name query fails, STATUS_UNSUCCESSFUL otherwise
            wchar_t name[NAME_WCHAR_COUNT];                     // normalized name, opened name if only its query succeeds, empty if none does, queried only at passive level for a file object that is no paging file, cut at its beginning if TRUNCATED_NAME is set
            wchar_t altitude[ALTITUDE_WCHAR_COUNT];
            wchar_t processName[PROCESS_NAME_WCHAR_COUNT];      // image path of the process named by processId, cut at its beginning if TRUNCATED_PROCESS_NAME is set, System for the system process, empty if unknown
            Supplement supplement;
        };

        static_assert(sizeof(RecordData) == 3424u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, deviceObject) == 16u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, requestorMode) == 100u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, preOpIrql) == 102u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, transactionNotify) == 104u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, transactionSequence) == 108u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, parameters) == 112u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, stackTrace) == 168u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, normalizedNameStatus) == 744u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, name) == 752u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, altitude) == 1776u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, processName) == 1808u, "protocol::RecordData layout drift");
        static_assert(offsetof(RecordData, supplement) == 2320u, "protocol::RecordData layout drift");

        struct Record {
            uint32_t sequenceNumber;
            uint32_t totalDroppedCount;
            uint8_t reserved[8u];
            RecordData data;
        };

        static_assert(sizeof(Record) == 3440u, "protocol::Record layout drift");
        static_assert(offsetof(Record, data) == 16u, "protocol::Record layout drift");

        enum class Command : uint32_t {
            GetRecords,
            GetVersion,
        };

        struct CommandMessage {
            Command command;
            uint32_t reserved;
        };

        static_assert(sizeof(CommandMessage) == 8u, "protocol::CommandMessage layout drift");

    }

}
