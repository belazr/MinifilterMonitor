param(
    [Parameter(Mandatory)]
    [string]$TracePath
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $TracePath -PathType Leaf)) {
    Write-Host 'Trace not found'

    exit 1
}

$any = '.*'
$value = '[^,]+'
$cut = '\.\.\.'
$number = '-?\d+'
$boolean = '(True|False)'
$hex = '0x[0-9A-F]+'
$guid = '[0-9A-F]{8}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{4}-[0-9A-F]{12}'
$time = '\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}'
$directory = $any + '\\MiniMonTest\.tmp\\'
$executable = $any + '\\MiniMonTest\.exe'
$access = 'Desired Access: Generic Read\|Write Data/Add File\|Delete'
$share = 'ShareMode: Read\|Write\|Delete'
$created = $access + ', Disposition: Create, Options: Non-Directory File, Attributes: N, ' + $share + ', AllocationSize: 0'
$times = 'CreationTime: ' + $time + ', LastAccessTime: ' + $time + ', LastWriteTime: ' + $time + ', ChangeTime: ' + $time
$stat = 'FileId: ' + $hex + ', ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A, NumberOfLinks: 1, EffectiveAccess: ' + $value
$entries = '1: \., 2: \.\., 3: entry1'
$granted = 'Read Access Granted\|Write Access Granted'
$statistics = 'FileSystemType: ' + $value + ', Version: ' + $number + ', SizeOfCompleteStructure: ' + $number + ', UserFileReads: ' + $number + ', UserFileReadBytes: ' + $number + ', UserDiskReads: ' + $number + ', UserFileWrites: ' + $number + ', UserFileWriteBytes: ' + $number + ', UserDiskWrites: ' + $number + ', MetaDataReads: ' + $number + ', MetaDataReadBytes: ' + $number + ', MetaDataDiskReads: ' + $number + ', MetaDataWrites: ' + $number + ', MetaDataWriteBytes: ' + $number + ', MetaDataDiskWrites: ' + $number
$geometry = 'Cylinders: ' + $number + ', MediaType: ' + $value + ', TracksPerCylinder: ' + $number + ', SectorsPerTrack: ' + $number + ', BytesPerSector: ' + $number
$volume = '\\Device\\[^\\]+'
$partition = '(, PartitionOrdinal: ' + $number + ')?, StartingOffset: ' + $number + ', PartitionLength: ' + $number + ', PartitionNumber: ' + $number + ', RewritePartition: ' + $boolean + ', IsServicePartition: ' + $boolean
$sid = 'S-1-5-21-3664179068-802908425-4097507119-1001'

# what the record of each operation of the test executable must show, grouped by the major of the record
$operationChecks = [ordered]@{
    'IRP_MJ_CREATE' = [ordered]@{
        'create-new'           = @{ Status = 'STATUS_SUCCESS';               Details = $created + ', OpenResult: Created' }
        'create-open-missing'  = @{ Status = 'STATUS_OBJECT_NAME_NOT_FOUND'; Details = $access + ', Disposition: Open, Options: Non-Directory File, Attributes: N, ' + $share + ', AllocationSize: n/a' }
        'create-ea'            = @{ Status = 'STATUS_SUCCESS';               Details = $created + ', OpenResult: Created, EaLength: 24, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'create-ea-oversized'  = @{ Status = 'STATUS_SUCCESS';               Details = $created + ', OpenResult: Created, EaLength: 1040, 1: EaName: MINIMON, EaValueLength: 1024, EaValue: 0{64}' + $cut }
        'create-impersonating' = @{ Status = 'STATUS_SUCCESS';               Details = $created + ', Impersonating: ' + $value + ', OpenResult: Created' }
        # the record has a tag and no OpenResult because NTFS completes this create at the mount point before a file is opened
        'create-reparse'       = @{ Status = 'STATUS_REPARSE';               Details = $access + ', Disposition: Open, Options: Directory, Attributes: N, ' + $share + ', AllocationSize: n/a'; ReparseTag = 'MOUNT_POINT' }
        # Name is given because the record holds the last 512 characters, which are the two components below the directory of the operation
        'create-long-name'     = @{ Status = 'STATUS_SUCCESS';               Details = $created + ', OpenResult: Created'; Name = $cut + '(\\x{255}){2}' }
    }
    'IRP_MJ_READ' = [ordered]@{
        'read'             = @{ Status = 'STATUS_SUCCESS';     Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 16, ' + $any + 'Data: (4D){16}' }
        'read-oversized'   = @{ Status = 'STATUS_SUCCESS';     Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 64, ' + $any + 'Data: (4D){32}' + $cut }
        'read-short'       = @{ Status = 'STATUS_SUCCESS';     Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 64, ' + $any + 'Transferred: 16, Data: (4D){16}' }
        # Data is excluded because a read at the end of the file transfers nothing
        'read-end-of-file' = @{ Status = 'STATUS_END_OF_FILE'; Minor = 'IRP_MN_NORMAL'; Details = '(?!' + $any + 'Data: )Offset: 0, Length: 16(, ' + $any + ')?' }
        'read-key'         = @{ Status = 'STATUS_SUCCESS';     Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 16, Key: 0x4D4D, ' + $any + 'Data: (4D){16}' }
    }
    'IRP_MJ_WRITE' = [ordered]@{
        'write'             = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 16, ' + $any + 'Data: (4D){16}' }
        'write-oversized'   = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NORMAL'; Details = 'Offset: 0, Length: 64, ' + $any + 'Data: (4D){32}' + $cut }
        'write-end-of-file' = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NORMAL'; Details = 'Offset: EOF, Length: 16, ' + $any + 'Data: (4D){16}' }
    }
    'IRP_MJ_QUERY_INFORMATION' = [ordered]@{
        # Length is left open because NtQueryInformationFile tries FastIoQueryBasicInfo first, which takes no length
        'query-info-basic'                 = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileBasicInformation, Length: ' + $number + ', ' + $times + ', FileAttributes: A' }
        # Length is left open because NtQueryInformationFile tries FastIoQueryStandardInfo first, which takes no length
        'query-info-standard'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStandardInformation, Length: ' + $number + ', AllocationSize: 0, EndOfFile: 0, NumberOfLinks: 1, DeletePending: False, Directory: False' }
        'query-info-internal'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileInternalInformation, Length: 1024, IndexNumber: ' + $hex }
        'query-info-ea'                    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileEaInformation, Length: 1024, EaSize: 0' }
        'query-info-name'                  = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileNameInformation, Length: 1024, Name: ' + $directory + 'query-info-name' }
        'query-info-name-overflow'         = @{ Status = 'STATUS_BUFFER_OVERFLOW'; Details = 'Class: FileNameInformation, Length: 8, Name: \\.' + $cut }
        'query-info-position'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FilePositionInformation, Length: 1024, CurrentByteOffset: 0' }
        'query-info-all'                   = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileAllInformation, Length: 1024, ' + $times + ', FileAttributes: A, AllocationSize: 0, EndOfFile: 0, NumberOfLinks: 1, DeletePending: False, Directory: False, IndexNumber: ' + $hex + ', EaSize: 0, Access: ' + $any + 'CurrentByteOffset: 0, ' + $any + 'AlignmentRequirement: ' + $number + ', Name: ' + $directory + 'query-info-all' }
        'query-info-stream:second'         = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStreamInformation, Length: 1024, StreamName: ::\$DATA, StreamSize: 0, StreamAllocationSize: 0, StreamName: :second:\$DATA, StreamSize: 0, StreamAllocationSize: 0' }
        'query-info-compression'           = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileCompressionInformation, Length: 1024, CompressedFileSize: 0, CompressionFormat: None' }
        'query-info-network-open'          = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileNetworkOpenInformation, Length: 1024, ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A' }
        'query-info-attribute-tag'         = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileAttributeTagInformation, Length: 1024, Attributes: A' }
        'query-info-hard-link'             = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileHardLinkInformation, Length: 1024, BytesNeeded: ' + $number + ', EntriesReturned: 1, ParentFileId: ' + $hex + ', FileName: query-info-hard-link' }
        'query-info-standard-link'         = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStandardLinkInformation, Length: 1024, NumberOfAccessibleLinks: 1, TotalNumberOfLinks: 1, DeletePending: False, Directory: False' }
        'query-info-id'                    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileIdInformation, Length: 1024, VolumeSerialNumber: ' + $hex + ', FileId: ' + $hex }
        'query-info-desired-storage-class' = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileDesiredStorageClassInformation, Length: 1024, Class: ' + $value + ', Flags: ' + $value }
        'query-info-stat'                  = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStatInformation, Length: 1024, ' + $stat }
        'query-info-stat-lx'               = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStatLxInformation, Length: 1024, ' + $stat }
        'query-info-case-sensitive'        = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileCaseSensitiveInformation, Length: 1024, CaseSensitiveDir: False' }
        'query-info-storage-reserve-id'    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStorageReserveIdInformation, Length: 1024, StorageReserveId: ' + $value }
        'query-info-known-folder'          = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileKnownFolderInformation, Length: 1024, Type: ' + $value }
        'query-info-stream-reservation'    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStreamReservationInformation, Length: 1024, TrackedReservation: ' + $number + ', EnforcedReservation: ' + $number }
    }
    'IRP_MJ_SET_INFORMATION' = [ordered]@{
        'set-info-basic'                 = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileBasicInformation, Length: 40, FileAttributes: H' }
        # Length is left open because it includes the size of the target path
        'set-info-rename'                = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileRenameInformation, Length: ' + $number + ', ReplaceIfExists: True, FileName: ' + $directory + 'set-info-rename-target' }
        # Length is left open because it includes the size of the target path
        'set-info-link'                  = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileLinkInformation, Length: ' + $number + ', ReplaceIfExists: True, FileName: ' + $directory + 'set-info-link-target' }
        'set-info-disposition'           = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDispositionInformation, Length: 1, Delete: True' }
        'set-info-position'              = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FilePositionInformation, Length: 8, CurrentByteOffset: 8' }
        'set-info-allocation'            = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileAllocationInformation, Length: 8, AllocationSize: 4096' }
        'set-info-end-of-file'           = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileEndOfFileInformation, Length: 8, EndOfFile: 16' }
        'set-info-valid-data-length'     = @{ Status = 'STATUS_PRIVILEGE_NOT_HELD';             Details = 'Class: FileValidDataLengthInformation, Length: 8, ValidDataLength: 16' }
        'set-info-short-name'            = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileShortNameInformation, Length: 16, FileName: MIMO~1' }
        'set-info-disposition-ex'        = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDispositionInformationEx, Length: 4, Flags: Delete' }
        # Length is left open because it includes the size of the target path
        'set-info-rename-ex'             = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileRenameInformationEx, Length: ' + $number + ', Flags: POSIX Semantics, FileName: ' + $directory + 'set-info-rename-ex-target' }
        'set-info-desired-storage-class' = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDesiredStorageClassInformation, Length: 8, Class: FileStorageTierClassCapacity, Flags: None' }
        'set-info-case-sensitive'        = @{ Status = 'STATUS_INVALID_PARAMETER';              Details = 'Class: FileCaseSensitiveInformation, Length: 4, CaseSensitiveDir: True' }
        # Length is left open because it includes the size of the target path
        'set-info-link-ex'               = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileLinkInformationEx, Length: ' + $number + ', Flags: POSIX Semantics, FileName: ' + $directory + 'set-info-link-ex-target' }
        'set-info-storage-reserve-id'    = @{ Status = 'STATUS_STORAGE_RESERVE_DOES_NOT_EXIST'; Details = 'Class: FileStorageReserveIdInformation, Length: 4, StorageReserveId: StorageReserveIdSoft' }
        'set-info-known-folder'          = @{ Status = 'STATUS_INVALID_PARAMETER';              Details = 'Class: FileKnownFolderInformation, Length: 4, Type: KnownFolderDocuments' }
    }
    'IRP_MJ_QUERY_OPEN' = [ordered]@{
        'query-open-info' = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileStatInformation, ' + $stat }
    }
    'IRP_MJ_NETWORK_QUERY_OPEN' = [ordered]@{
        'network-query-open-info' = @{ Status = 'STATUS_SUCCESS'; Details = $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A' }
    }
    'IRP_MJ_QUERY_EA' = [ordered]@{
        'query-ea'             = @{ Status = 'STATUS_SUCCESS';        Details = 'Length: 1024, EaListLength: 0, Restart Scan, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'query-ea-list'        = @{ Status = 'STATUS_SUCCESS';        Details = 'Length: 1024, EaListLength: 13, Restart Scan, EaList: MINIMON, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'query-ea-list-padded' = @{ Status = 'STATUS_SUCCESS';        Details = 'Length: 1024, EaListLength: 300, Restart Scan, EaList: MINIMON, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'query-ea-oversized'   = @{ Status = 'STATUS_SUCCESS';        Details = 'Length: 4096, EaListLength: 0, Restart Scan, 1: EaName: MINIMON, EaValueLength: 2048, EaValue: 0{64}' + $cut }
        'query-ea-missing'     = @{ Status = 'STATUS_NO_EAS_ON_FILE'; Details = 'Length: 1024, EaListLength: 0, Restart Scan' }
    }
    'IRP_MJ_SET_EA' = [ordered]@{
        'set-ea'           = @{ Status = 'STATUS_SUCCESS';             Details = 'Length: 24, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'set-ea-oversized' = @{ Status = 'STATUS_SUCCESS';             Details = 'Length: 2064, 1: EaName: MINIMON, EaValueLength: 2048, EaValue: 0{64}' + $cut }
        # the record has the length and no entry because the buffer NtSetEaFile gets is never committed, so the filter cannot copy it
        'set-ea-reserved'  = @{ Status = 'STATUS_INVALID_USER_BUFFER'; Details = 'Length: 24' }
    }
    'IRP_MJ_FLUSH_BUFFERS' = [ordered]@{
        'flush' = @{ Status = 'STATUS_SUCCESS'; Minor = ''; Details = '' }
    }
    'IRP_MJ_QUERY_VOLUME_INFORMATION' = [ordered]@{
        # VolumeCreationTime and VolumeLabel are optional because the record leaves out a creation time of zero and an empty label
        'query-volume-info-volume'       = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsVolumeInformation, Length: 1024, (VolumeCreationTime: ' + $time + ', )?VolumeSerialNumber: [0-9A-F]{4}-[0-9A-F]{4}, SupportsObjects: ' + $boolean + '(, VolumeLabel: ' + $any + ')?' }
        'query-volume-info-size'         = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsSizeInformation, Length: 1024, TotalAllocationUnits: ' + $number + ', AvailableAllocationUnits: ' + $number + ', SectorsPerAllocationUnit: ' + $number + ', BytesPerSector: ' + $number }
        'query-volume-info-attribute'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsAttributeInformation, Length: 1024, FileSystemAttributes: ' + $value + ', MaximumComponentNameLength: ' + $number + ', FileSystemName: ' + $value }
        'query-volume-info-control'      = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsControlInformation, Length: 1024, FreeSpaceStartFiltering: ' + $number + ', FreeSpaceThreshold: ' + $number + ', FreeSpaceStopFiltering: ' + $number + ', DefaultQuotaThreshold: ' + $number + ', DefaultQuotaLimit: ' + $number + ', FileSystemControlFlags: ' + $value }
        'query-volume-info-full-size'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsFullSizeInformation, Length: 1024, TotalAllocationUnits: ' + $number + ', CallerAvailableAllocationUnits: ' + $number + ', ActualAvailableAllocationUnits: ' + $number + ', SectorsPerAllocationUnit: ' + $number + ', BytesPerSector: ' + $number }
        'query-volume-info-sector-size'  = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsSectorSizeInformation, Length: 1024, LogicalBytesPerSector: ' + $number + ', PhysicalBytesPerSectorForAtomicity: ' + $number + ', PhysicalBytesPerSectorForPerformance: ' + $number + ', FileSystemEffectivePhysicalBytesPerSectorForAtomicity: ' + $number + ', Flags: ' + $hex + ', ByteOffsetForSectorAlignment: ' + $number + ', ByteOffsetForPartitionAlignment: ' + $number }
        'query-volume-info-data-copy'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsDataCopyInformation, Length: 1024, NumberOfCopies: ' + $number }
        'query-volume-info-full-size-ex' = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsFullSizeInformationEx, Length: 1024, ActualTotalAllocationUnits: ' + $number + ', ActualAvailableAllocationUnits: ' + $number + ', ActualPoolUnavailableAllocationUnits: ' + $number + ', CallerTotalAllocationUnits: ' + $number + ', CallerAvailableAllocationUnits: ' + $number + ', CallerPoolUnavailableAllocationUnits: ' + $number + ', UsedAllocationUnits: ' + $number + ', TotalReservedAllocationUnits: ' + $number + ', VolumeStorageReserveAllocationUnits: ' + $number + ', AvailableCommittedAllocationUnits: ' + $number + ', PoolAvailableAllocationUnits: ' + $number + ', SectorsPerAllocationUnit: ' + $number + ', BytesPerSector: ' + $number }
    }
    'IRP_MJ_SET_VOLUME_INFORMATION' = [ordered]@{
        'set-volume-info-label' = @{ Status = 'STATUS_ACCESS_DENIED'; Details = 'Class: FileFsLabelInformation, Length: 18, VolumeLabel: MINIMON' }
    }
    'IRP_MJ_DIRECTORY_CONTROL' = [ordered]@{
        'query-directory-info-directory'        = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-full'             = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileFullDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-both'             = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileBothDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-names'            = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileNamesInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-both'          = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdBothDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-full'          = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdFullDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-global-tx'     = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdGlobalTxDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-extd'          = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdExtdDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-extd-both'     = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdExtdBothDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-64-extd'       = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileId64ExtdDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-64-extd-both'  = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileId64ExtdBothDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-all-extd'      = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdAllExtdDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-id-all-extd-both' = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileIdAllExtdBothDirectoryInformation, Length: 4096, ' + $entries }
        'query-directory-info-oversized'        = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, ' + $entries + ', 4: entry2, 5: entry3, 6: entry4, 7: entry5, ' + $cut }
        'query-directory-info-single'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, Return Single Entry, 1: \.' }
        'query-directory-info-filter'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, Filter: entry\*, 1: entry1' }
        'notify-directory'                      = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY';    Details = 'Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-watch-tree'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY';    Details = 'Length: 4096, Watch Tree, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-ex-extended'          = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX'; Details = 'Class: DirectoryNotifyExtendedInformation, Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-ex-full'              = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX'; Details = 'Class: DirectoryNotifyFullInformation, Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
    }
    'IRP_MJ_FILE_SYSTEM_CONTROL' = [ordered]@{
        'filesystem-get-compression'               = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_GET_COMPRESSION, InputBufferLength: 0, OutputBufferLength: 1024, ' + $granted + ', CompressionFormat: None' }
        'filesystem-set-compression'               = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_SET_COMPRESSION, InputBufferLength: 2, OutputBufferLength: 1024, ' + $granted + ', CompressionFormat: Default' }
        'filesystem-get-statistics'                = @{ Status = 'STATUS_BUFFER_OVERFLOW';        Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_FILESYSTEM_GET_STATISTICS, InputBufferLength: 0, OutputBufferLength: 56, ' + $granted + ', ' + $statistics }
        'filesystem-get-ntfs-volume-data'          = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_GET_NTFS_VOLUME_DATA, InputBufferLength: 0, OutputBufferLength: 1024, ' + $granted + ', VolumeSerialNumber: ' + $hex + ', NumberSectors: ' + $number + ', TotalClusters: ' + $number + ', FreeClusters: ' + $number + ', TotalReserved: ' + $number + ', BytesPerSector: ' + $number + ', BytesPerCluster: ' + $number + ', BytesPerFileRecordSegment: ' + $number + ', ClustersPerFileRecordSegment: ' + $number + ', MftValidDataLength: ' + $number + ', MftStartLcn: ' + $number + ', Mft2StartLcn: ' + $number + ', MftZoneStart: ' + $number + ', MftZoneEnd: ' + $number }
        'filesystem-set-reparse-point'             = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_SET_REPARSE_POINT, InputBufferLength: 116, OutputBufferLength: 0, ' + $granted + ', ReparseTag: MOUNT_POINT, SubstituteName: \\\?\?\\C:\\MiniMonTest\.missing, PrintName: C:\\MiniMonTest\.missing' }
        'filesystem-get-reparse-point'             = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_GET_REPARSE_POINT, InputBufferLength: 0, OutputBufferLength: 1024, ' + $granted + ', ReparseTag: MOUNT_POINT, SubstituteName: \\\?\?\\C:\\MiniMonTest\.missing, PrintName: C:\\MiniMonTest\.missing' }
        'filesystem-delete-reparse-point'          = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_DELETE_REPARSE_POINT, InputBufferLength: 8, OutputBufferLength: 0, ' + $granted + ', ReparseTag: MOUNT_POINT' }
        'filesystem-create-or-get-object-id'       = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_CREATE_OR_GET_OBJECT_ID, InputBufferLength: 0, OutputBufferLength: 1024, ' + $granted + ', ObjectId: ' + $guid + ', BirthVolumeId: ' + $guid + ', BirthObjectId: ' + $guid + ', DomainId: ' + $guid }
        'filesystem-set-sparse'                    = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_SET_SPARSE, InputBufferLength: 1, OutputBufferLength: 1024, ' + $granted + ', SetSparse: True' }
        'filesystem-set-zero-data'                 = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_SET_ZERO_DATA, InputBufferLength: 16, OutputBufferLength: 1024, ' + $granted + ', FileOffset: 0, BeyondFinalZero: 16' }
        'filesystem-query-allocated-ranges'        = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_QUERY_ALLOCATED_RANGES, InputBufferLength: 16, OutputBufferLength: 1024, ' + $granted + ', FileOffset: 0, Length: 4587520, (\d+: FileOffset: ' + $number + ', Length: ' + $number + ', ){34}' + $cut }
        'filesystem-read-file-usn-data'            = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_READ_FILE_USN_DATA, InputBufferLength: 4, OutputBufferLength: 1024, ' + $granted + ', MinMajorVersion: 3, MaxMajorVersion: 3, FileName: filesystem-read-file-usn-data, Usn: ' + $number + ', FileReferenceNumber: ' + $hex + ', ParentFileReferenceNumber: ' + $hex }
        'filesystem-file-prefetch'                 = @{ Status = 'STATUS_ACCESS_DENIED';          Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_FILE_PREFETCH, InputBufferLength: 24, OutputBufferLength: 1024, ' + $granted + ', Type: For Create Ex, Count: 1, Prefetch: 0x4D4D' }
        'filesystem-query-persistent-volume-state' = @{ Status = 'STATUS_SUCCESS';                Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_QUERY_PERSISTENT_VOLUME_STATE, InputBufferLength: 16, OutputBufferLength: 1024, ' + $granted + ', VolumeFlags: None, FlagMask: PERSISTENT_VOLUME_STATE_SHORT_NAME_CREATION_DISABLED, Version: 1, VolumeFlags: ' + $value }
        'filesystem-get-statistics-ex'             = @{ Status = 'STATUS_BUFFER_OVERFLOW';        Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: FSCTL_FILESYSTEM_GET_STATISTICS_EX, InputBufferLength: 0, OutputBufferLength: 104, ' + $granted + ', ' + $statistics }
        'filesystem-unknown-in-direct'             = @{ Status = 'STATUS_INVALID_DEVICE_REQUEST'; Minor = 'IRP_MN_USER_FS_REQUEST'; Details = 'Control: 0x93FFD \(Device: FILE_DEVICE_FILE_SYSTEM, Function: 4095, Method: METHOD_IN_DIRECT, Access: FILE_ANY_ACCESS\), InputBufferLength: 40, OutputBufferLength: 16, ' + $granted + ', InputBuffer: (4D){32}' + $cut + ', OutputBuffer: (6D){16}' }
    }
    # Name is given for all operations because they are sent on a volume handle, so the records have the name of the volume
    'IRP_MJ_DEVICE_CONTROL' = [ordered]@{
        'deviceio-get-drive-geometry'      = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_DISK_GET_DRIVE_GEOMETRY, InputBufferLength: 0, OutputBufferLength: 1024, ' + $geometry; Name = $volume }
        'deviceio-get-drive-geometry-ex'   = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, InputBufferLength: 0, OutputBufferLength: 1024, ' + $geometry + ', DiskSize: ' + $number; Name = $volume }
        # PartitionOrdinal and Name are optional because the record leaves out an ordinal of zero and an empty name
        'deviceio-get-partition-info-ex'   = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_DISK_GET_PARTITION_INFO_EX, InputBufferLength: 0, OutputBufferLength: 1024, PartitionStyle: (MBR' + $partition + ', PartitionType: ' + $hex + ', BootIndicator: ' + $boolean + ', RecognizedPartition: ' + $boolean + ', HiddenSectors: ' + $number + ', PartitionId: ' + $guid + '|GPT' + $partition + ', PartitionType: ' + $guid + ', PartitionId: ' + $guid + ', Attributes: ' + $hex + '(, Name: ' + $any + ')?|RAW' + $partition + ')'; Name = $volume }
        'deviceio-get-disk-attributes'     = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_DISK_GET_DISK_ATTRIBUTES, InputBufferLength: 0, OutputBufferLength: 1024, Version: ' + $number + ', Attributes: ' + $value; Name = $volume }
        'deviceio-get-media-types-ex'      = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_STORAGE_GET_MEDIA_TYPES_EX, InputBufferLength: 0, OutputBufferLength: 1024, OutputBuffer: [0-9A-F]{64}' + $cut; Name = $volume }
        'deviceio-get-hotplug-info'        = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_STORAGE_GET_HOTPLUG_INFO, InputBufferLength: 0, OutputBufferLength: 1024, Size: ' + $number + ', MediaRemovable: ' + $boolean + ', MediaHotplug: ' + $boolean + ', DeviceHotplug: ' + $boolean + ', WriteCacheEnableOverride: ' + $boolean; Name = $volume }
        'deviceio-get-device-number'       = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_STORAGE_GET_DEVICE_NUMBER, InputBufferLength: 0, OutputBufferLength: 1024, DeviceType: ' + $value + ', DeviceNumber: ' + $number + ', PartitionNumber: (\d+|n/a)'; Name = $volume }
        'deviceio-get-device-number-ex'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_STORAGE_GET_DEVICE_NUMBER_EX, InputBufferLength: 0, OutputBufferLength: 1024, Version: ' + $number + ', Size: ' + $number + ', Flags: ' + $value + ', DeviceType: ' + $value + ', DeviceNumber: ' + $number + ', DeviceGuid: ' + $guid + ', PartitionNumber: (\d+|n/a)'; Name = $volume }
        'deviceio-query-property'          = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_STORAGE_QUERY_PROPERTY, InputBufferLength: 12, OutputBufferLength: 1024, PropertyId: StorageDeviceProperty, QueryType: PropertyStandardQuery, Version: ' + $number + ', Size: ' + $number; Name = $volume }
        'deviceio-get-volume-disk-extents' = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, InputBufferLength: 0, OutputBufferLength: 1024, NumberOfDiskExtents: ' + $number + ', 1: DiskNumber: ' + $number + ', StartingOffset: ' + $number + ', ExtentLength: ' + $number + '(, \d+: DiskNumber: ' + $number + ', StartingOffset: ' + $number + ', ExtentLength: ' + $number + ')*'; Name = $volume }
        'deviceio-is-dynamic'              = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_VOLUME_IS_DYNAMIC, InputBufferLength: 0, OutputBufferLength: 1024, IsDynamic: ' + $boolean; Name = $volume }
        'deviceio-is-csv'                  = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_VOLUME_IS_CSV, InputBufferLength: 0, OutputBufferLength: 1024, IsCsv: ' + $boolean; Name = $volume }
        'deviceio-query-device-name'       = @{ Status = 'STATUS_SUCCESS'; Details = 'Control: IOCTL_MOUNTDEV_QUERY_DEVICE_NAME, InputBufferLength: 0, OutputBufferLength: 1024, Name: ' + $volume; Name = $volume }
    }
    'IRP_MJ_LOCK_CONTROL' = [ordered]@{
        'lock'     = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_LOCK';          Details = 'Exclusive: True, Offset: 0, Length: 16, Fail Immediately: True' }
        'lock-key' = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_LOCK';          Details = 'Exclusive: True, Offset: 0, Length: 16, Key: 0x4D4D, Fail Immediately: True' }
        'unlock'   = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_UNLOCK_SINGLE'; Details = 'Offset: 0, Length: 16' }
    }
    'IRP_MJ_QUERY_SECURITY' = [ordered]@{
        'query-security'          = @{ Status = 'STATUS_SUCCESS';         Details = 'Information: Owner\|Group\|DACL, Length: 1024, Descriptor: O:' + $value + 'G:' + $value + 'D:.*\(.+\)' }
        'query-security-overflow' = @{ Status = 'STATUS_BUFFER_OVERFLOW'; Details = 'Information: Owner\|Group\|DACL, Length: 8' }
    }
    'IRP_MJ_SET_SECURITY' = [ordered]@{
        'set-security' = @{ Status = 'STATUS_SUCCESS'; Details = 'Information: DACL, Descriptor: D:\(A;;FA;;;WD\)' }
    }
    'IRP_MJ_QUERY_QUOTA' = [ordered]@{
        # ChangeTime is optional because the record leaves out a change time of zero
        'query-quota' = @{ Status = 'STATUS_SUCCESS'; Details = 'Length: 256, SidListLength: 36, Return Single Entry, SidList: ' + $sid + ', 1: Sid: ' + $sid + '(, ChangeTime: ' + $time + ')?, QuotaUsed: ' + $number + ', QuotaThreshold: ' + $number + ', QuotaLimit: ' + $number }
    }
    'IRP_MJ_SET_QUOTA' = [ordered]@{
        'set-quota' = @{ Status = 'STATUS_ACCESS_DENIED'; Details = 'Length: 72, 1: Sid: ' + $sid + ', QuotaUsed: 0, QuotaThreshold: 0, QuotaLimit: -2' }
    }
    'IRP_MJ_ACQUIRE_FOR_SECTION_SYNCHRONIZATION' = [ordered]@{
        # the record has STATUS_FILE_LOCKED_WITH_WRITERS because the target is open for writing, NtCreateSection itself returns STATUS_SUCCESS
        'section' = @{ Status = 'STATUS_FILE_LOCKED_WITH_WRITERS'; Details = 'SyncType: SyncTypeCreateSection, PageProtection: PAGE_READWRITE, AllocationAttributes: SEC_COMMIT' }
    }
}

function Test-RecordMatch($record, $columnPatterns) {

    foreach ($column in $columnPatterns.Keys) {

        # the pattern is anchored because it has to match the whole value of the column
        if ($record.$column -cnotmatch ('^(?:' + $columnPatterns[$column] + ')$')) {

            return $false
        }

    }

    return $true
}

function Test-OperationChecks($records) {

    foreach ($major in $operationChecks.Keys) {
        $majorRecords = @($records | Where-Object { $_.Major -ceq $major })

        foreach ($name in $operationChecks[$major].Keys) {
            $columnPatterns = $operationChecks[$major][$name].Clone()

            if (-not $columnPatterns.ContainsKey('Name')) {
                $columnPatterns.Name = $directory + $name
            }

            if (-not $columnPatterns.ContainsKey('ProcessName')) {
                $columnPatterns.ProcessName = $executable
            }

            $matchingRecords = @($majorRecords | Where-Object { Test-RecordMatch $_ $columnPatterns })
            $failure = ''

            if (-not $matchingRecords.Count) {
                $failure = 'no record matches'
            }

            [pscustomobject]@{ Check = $name; Failure = $failure }
        }

    }

}

# what no record of the trace may show
$absenceChecks = [ordered]@{
    'no raw sentinel offset'                                         = @{ Details = $any + '(?<![A-Za-z])Offset: -[12](?!\d)' + $any }
    'no bare buffer label'                                           = @{ Details = $any + '(InputBuffer|OutputBuffer): (' + $cut + ')?(, ' + $any + ')?' }
    'no bare Descriptor label'                                       = @{ Details = $any + 'Descriptor: (, ' + $any + ')?' }
    'no bare Prefetch label'                                         = @{ Details = $any + 'Prefetch: (, ' + $any + ')?' }
    'no change notify entry with an empty name'                      = @{ Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY(_EX)?'; Details = $any + 'Action: ' + $value + ', FileName: (, ' + $any + ')?' }
    'no name truncation mark on a name below the limit'              = @{ Name = '(?!' + $cut + '.{512}( \[opened: normalize 0x[0-9A-F]{8}\])?$)' + $cut + $any }
    'no successful user-mode read at passive level without its data' = @{ Major = 'IRP_MJ_READ'; RequestorMode = 'User'; Status = 'STATUS_SUCCESS'; PostOpIrql = 'Passive'; Details = '(?!' + $any + 'Data: )' + $any + 'Length: [1-9]\d*' + $any }
    'no successful user-mode write without its data'                 = @{ Major = 'IRP_MJ_WRITE'; RequestorMode = 'User'; Status = 'STATUS_SUCCESS'; Details = '(?!' + $any + 'Data: )' + $any + 'Length: [1-9]\d*' + $any }
    'no successful paging write without its data'                    = @{ Major = 'IRP_MJ_WRITE'; Status = 'STATUS_SUCCESS'; Details = '(?!' + $any + 'Data: )' + $any + 'Length: [1-9]\d*, ' + $any + 'Paging I/O' + $any }
    'no successful fast I/O information query without its answer'    = @{ Opr = 'FASTIO'; Major = 'IRP_MJ_QUERY_INFORMATION'; Status = 'STATUS_SUCCESS'; Details = 'Class: ' + $value + ', Length: ' + $number }
    'no set sparse request without an input and without SetSparse'   = @{ Major = 'IRP_MJ_FILE_SYSTEM_CONTROL'; Details = '(?!' + $any + 'SetSparse: True)Control: FSCTL_SET_SPARSE, InputBufferLength: 0, ' + $any }
    'no record of the system process without the name System'        = @{ ProcessId = '4'; ProcessName = '(?!System$)' + $any }
}

function Test-AbsenceChecks($records) {

    foreach ($name in $absenceChecks.Keys) {
        $columnPatterns = $absenceChecks[$name]
        $matchingRecords = @($records | Where-Object { Test-RecordMatch $_ $columnPatterns })
        $failure = ''

        if ($matchingRecords.Count) {
            $failure = "$($matchingRecords.Count) records, the first is $($matchingRecords[0].SeqNum)"
        }

        [pscustomobject]@{ Check = $name; Failure = $failure }
    }

}

# what a column must show in every record of the trace
$columnChecks = [ordered]@{
    RequestorMode  = 'User|Kernel'
    IoPriorityHint = 'Very Low|Low|Normal|High|Critical'
    PreOpIrql      = 'Passive|APC|Dispatch'
    PostOpIrql     = 'Passive|APC|Dispatch'
    Opr            = 'IRP|FASTIO|FSFILTER|OTHER'
}

function Test-ColumnChecks($records) {
    # a transaction record is left out because the client fills none of these columns for it
    $nonTransactionRecords = @($records | Where-Object { $_.Opr -cne 'TX' })

    foreach ($column in $columnChecks.Keys) {
        $columnPatterns = @{ $column = $columnChecks[$column] }
        $failingRecords = @($nonTransactionRecords | Where-Object { -not (Test-RecordMatch $_ $columnPatterns) })
        $failure = ''

        if ($failingRecords.Count) {
            $failure = "$($failingRecords.Count) records, the first is $($failingRecords[0].SeqNum)"
        }

        [pscustomobject]@{ Check = "$column on every non-transaction record"; Failure = $failure }
    }

}

$lines = @(Get-Content -LiteralPath $TracePath -Encoding UTF8)
$columns = $lines[0] -split ';'
$checkedColumns = @('Major', 'Name', 'ProcessName', 'SeqNum', 'Opr') + @($operationChecks.Values | ForEach-Object { $_.Values } | ForEach-Object { $_.Keys }) + @($absenceChecks.Values | ForEach-Object { $_.Keys }) + @($columnChecks.Keys) | Select-Object -Unique
$missingColumns = @($checkedColumns | Where-Object { $_ -notin $columns })

if ($missingColumns.Count) {
    Write-Host "The trace has no $($missingColumns -join ', ') column"

    exit 1
}

$records = @($lines | ConvertFrom-Csv -Delimiter ';')
$results = @(Test-OperationChecks $records) + @(Test-AbsenceChecks $records) + @(Test-ColumnChecks $records)
$failedCount = 0

foreach ($result in $results) {

    if ($result.Failure) {
        Write-Host "FAIL: $($result.Check), $($result.Failure)"
        $failedCount++
    }
    else {
        Write-Host "PASS: $($result.Check)"
    }

}

Write-Host "Checks: $($results.Count), failed: $failedCount"

if ($failedCount) {

    exit 1
}

exit 0
