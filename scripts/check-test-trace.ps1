param(
    [Parameter(Mandatory)]
    [string]$TracePath
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $TracePath -PathType Leaf)) {
    Write-Host 'Trace not found'

    exit 1
}

$any = '[^;]*'
$value = '[^,;]+'
$cut = '\.\.\.'
$hex = '0x[0-9A-F]+'
$time = '\d{4}-\d{2}-\d{2} \d{2}:\d{2}:\d{2}'
$times = 'CreationTime: ' + $time + ', LastAccessTime: ' + $time + ', LastWriteTime: ' + $time + ', ChangeTime: ' + $time
$entries = '1: \., 2: \.\., 3: entry1'

# what the record of each operation of the test executable must show, grouped by the major of the record
$checks = [ordered]@{
    'IRP_MJ_CREATE' = [ordered]@{
        'create-new'           = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'Disposition: Create, ' + $any + 'OpenResult: Created' }
        'create-open-missing'  = @{ Status = 'STATUS_OBJECT_NAME_NOT_FOUND'; Details = $any + 'Disposition: Open, ' + $any }
        'create-ea'            = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'OpenResult: Created, EaLength: 24, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0{16}' }
        'create-ea-oversized'  = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'OpenResult: Created, EaLength: 1040, 1: EaName: MINIMON, EaValueLength: 1024, EaValue: 0{64}' + $cut }
        'create-impersonating' = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'Impersonating: ' + $value + ', OpenResult: Created' }
        # the record has a tag and no OpenResult because NTFS completes this create at the mount point before a file is opened
        'create-reparse'       = @{ Status = 'STATUS_REPARSE';               Details = '(?!' + $any + 'OpenResult: )' + $any; ReparseTag = 'MOUNT_POINT' }
        # Name is given because the record does not end in the operation name
        'create-long-name'     = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'Disposition: Create, ' + $any + 'OpenResult: Created'; Name = '(?=[^;]{512}' + $cut + ';)' + $any + '\\MiniMonTest\.tmp\\create-long-name\\' + $any + $cut }
    }
    'IRP_MJ_READ' = [ordered]@{
        'read'             = @{ Status = 'STATUS_SUCCESS';     Details = 'Offset: 0, Length: 16, ' + $any + 'Data: (4D){16}' }
        'read-oversized'   = @{ Status = 'STATUS_SUCCESS';     Details = 'Offset: 0, Length: 64, ' + $any + 'Data: (4D){32}' + $cut }
        'read-short'       = @{ Status = 'STATUS_SUCCESS';     Details = 'Offset: 0, Length: 64, ' + $any + 'Transferred: 16, Data: (4D){16}' }
        # Data is excluded because a read at the end of the file transfers nothing
        'read-end-of-file' = @{ Status = 'STATUS_END_OF_FILE'; Details = '(?!' + $any + 'Data: )Offset: 0, Length: 16(, ' + $any + ')?' }
        'read-key'         = @{ Status = 'STATUS_SUCCESS';     Details = 'Offset: 0, Length: 16, Key: 0x4D4D, ' + $any + 'Data: (4D){16}' }
    }
    'IRP_MJ_WRITE' = [ordered]@{
        'write'             = @{ Status = 'STATUS_SUCCESS'; Details = 'Offset: 0, Length: 16, ' + $any + 'Data: (4D){16}' }
        'write-oversized'   = @{ Status = 'STATUS_SUCCESS'; Details = 'Offset: 0, Length: 64, ' + $any + 'Data: (4D){32}' + $cut }
        'write-end-of-file' = @{ Status = 'STATUS_SUCCESS'; Details = 'Offset: EOF, Length: 16, ' + $any + 'Data: (4D){16}' }
    }
    'IRP_MJ_QUERY_INFORMATION' = [ordered]@{
        # Length is left open because NtQueryInformationFile tries FastIoQueryBasicInfo first, which takes no length
        'query-info-basic'                 = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileBasicInformation, Length: ' + $value + ', ' + $times + ', FileAttributes: A' }
        # Length is left open because NtQueryInformationFile tries FastIoQueryStandardInfo first, which takes no length
        'query-info-standard'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStandardInformation, Length: ' + $value + ', AllocationSize: 0, EndOfFile: 0, NumberOfLinks: 1, DeletePending: False, Directory: False' }
        'query-info-internal'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileInternalInformation, Length: 1024, IndexNumber: ' + $hex }
        'query-info-ea'                    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileEaInformation, Length: 1024, EaSize: 0' }
        'query-info-name'                  = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileNameInformation, Length: 1024, Name: ' + $any + '\\MiniMonTest\.tmp\\query-info-name' }
        'query-info-name-overflow'         = @{ Status = 'STATUS_BUFFER_OVERFLOW'; Details = 'Class: FileNameInformation, Length: 8, Name: \\[^;]' + $cut }
        'query-info-position'              = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FilePositionInformation, Length: 1024, CurrentByteOffset: 0' }
        'query-info-all'                   = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileAllInformation, Length: 1024, ' + $times + ', FileAttributes: A, AllocationSize: 0, EndOfFile: 0, NumberOfLinks: 1, DeletePending: False, Directory: False, IndexNumber: ' + $hex + ', EaSize: 0, Access: ' + $any + 'CurrentByteOffset: 0, ' + $any + 'AlignmentRequirement: ' + $value + ', Name: ' + $any + '\\MiniMonTest\.tmp\\query-info-all' }
        'query-info-stream'                = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStreamInformation, Length: 1024, StreamName: ::\$DATA, StreamSize: 0, StreamAllocationSize: 0' }
        'query-info-compression'           = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileCompressionInformation, Length: 1024, CompressedFileSize: 0, CompressionFormat: None' }
        'query-info-network-open'          = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileNetworkOpenInformation, Length: 1024, ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A' }
        'query-info-attribute-tag'         = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileAttributeTagInformation, Length: 1024, Attributes: A' }
        'query-info-hard-link'             = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileHardLinkInformation, Length: 1024, BytesNeeded: ' + $value + ', EntriesReturned: 1, ParentFileId: ' + $hex + ', FileName: query-info-hard-link' }
        'query-info-standard-link'         = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStandardLinkInformation, Length: 1024, NumberOfAccessibleLinks: 1, TotalNumberOfLinks: 1, DeletePending: False, Directory: False' }
        'query-info-id'                    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileIdInformation, Length: 1024, VolumeSerialNumber: ' + $hex + ', FileId: ' + $hex }
        'query-info-desired-storage-class' = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileDesiredStorageClassInformation, Length: 1024, Class: ' + $value + ', Flags: ' + $value }
        'query-info-stat'                  = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStatInformation, Length: 1024, FileId: ' + $hex + ', ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A, NumberOfLinks: 1, EffectiveAccess: ' + $value }
        'query-info-stat-lx'               = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStatLxInformation, Length: 1024, FileId: ' + $hex + ', ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A, NumberOfLinks: 1, EffectiveAccess: ' + $value + $any }
        'query-info-case-sensitive'        = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileCaseSensitiveInformation, Length: 1024, CaseSensitiveDir: False' }
        'query-info-storage-reserve-id'    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStorageReserveIdInformation, Length: 1024, StorageReserveId: ' + $value }
        'query-info-known-folder'          = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileKnownFolderInformation, Length: 1024, Type: ' + $value }
        'query-info-stream-reservation'    = @{ Status = 'STATUS_SUCCESS';         Details = 'Class: FileStreamReservationInformation, Length: 1024, TrackedReservation: ' + $value + ', EnforcedReservation: ' + $value }
    }
    'IRP_MJ_SET_INFORMATION' = [ordered]@{
        'set-info-basic'                 = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileBasicInformation, Length: 40, FileAttributes: H' }
        # Length is left open because it includes the size of the target path
        'set-info-rename'                = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileRenameInformation, Length: ' + $value + ', ReplaceIfExists: True, FileName: ' + $any + '\\MiniMonTest\.tmp\\set-info-rename-target' }
        # Length is left open because it includes the size of the target path
        'set-info-link'                  = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileLinkInformation, Length: ' + $value + ', ReplaceIfExists: True, FileName: ' + $any + '\\MiniMonTest\.tmp\\set-info-link-target' }
        'set-info-disposition'           = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDispositionInformation, Length: 1, Delete: True' }
        'set-info-position'              = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FilePositionInformation, Length: 8, CurrentByteOffset: 8' }
        'set-info-allocation'            = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileAllocationInformation, Length: 8, AllocationSize: 4096' }
        'set-info-end-of-file'           = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileEndOfFileInformation, Length: 8, EndOfFile: 16' }
        'set-info-valid-data-length'     = @{ Status = 'STATUS_PRIVILEGE_NOT_HELD';             Details = 'Class: FileValidDataLengthInformation, Length: 8, ValidDataLength: 16' }
        'set-info-short-name'            = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileShortNameInformation, Length: 16, FileName: MIMO~1' }
        'set-info-disposition-ex'        = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDispositionInformationEx, Length: 4, Flags: Delete' }
        # Length is left open because it includes the size of the target path
        'set-info-rename-ex'             = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileRenameInformationEx, Length: ' + $value + ', Flags: POSIX Semantics, FileName: ' + $any + '\\MiniMonTest\.tmp\\set-info-rename-ex-target' }
        'set-info-desired-storage-class' = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileDesiredStorageClassInformation, Length: 8, Class: FileStorageTierClassCapacity, Flags: None' }
        'set-info-case-sensitive'        = @{ Status = 'STATUS_INVALID_PARAMETER';              Details = 'Class: FileCaseSensitiveInformation, Length: 4, CaseSensitiveDir: True' }
        # Length is left open because it includes the size of the target path
        'set-info-link-ex'               = @{ Status = 'STATUS_SUCCESS';                        Details = 'Class: FileLinkInformationEx, Length: ' + $value + ', Flags: POSIX Semantics, FileName: ' + $any + '\\MiniMonTest\.tmp\\set-info-link-ex-target' }
        'set-info-storage-reserve-id'    = @{ Status = 'STATUS_STORAGE_RESERVE_DOES_NOT_EXIST'; Details = 'Class: FileStorageReserveIdInformation, Length: 4, StorageReserveId: StorageReserveIdSoft' }
        'set-info-known-folder'          = @{ Status = 'STATUS_INVALID_PARAMETER';              Details = 'Class: FileKnownFolderInformation, Length: 4, Type: KnownFolderDocuments' }
    }
    'IRP_MJ_QUERY_OPEN' = [ordered]@{
        'query-open-info' = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileStatInformation, FileId: ' + $hex + ', ' + $times + ', AllocationSize: 0, EndOfFile: 0, FileAttributes: A, NumberOfLinks: 1, EffectiveAccess: ' + $value }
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
        'query-volume-info-volume'       = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsVolumeInformation, Length: 1024, (VolumeCreationTime: ' + $time + ', )?VolumeSerialNumber: [0-9A-F]{4}-[0-9A-F]{4}, SupportsObjects: ' + $value + '(, VolumeLabel: ' + $any + ')?' }
        'query-volume-info-size'         = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsSizeInformation, Length: 1024, TotalAllocationUnits: ' + $value + ', AvailableAllocationUnits: ' + $value + ', SectorsPerAllocationUnit: ' + $value + ', BytesPerSector: ' + $value }
        'query-volume-info-attribute'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsAttributeInformation, Length: 1024, FileSystemAttributes: ' + $value + ', MaximumComponentNameLength: ' + $value + ', FileSystemName: ' + $value }
        'query-volume-info-control'      = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsControlInformation, Length: 1024, FreeSpaceStartFiltering: ' + $value + ', FreeSpaceThreshold: ' + $value + ', FreeSpaceStopFiltering: ' + $value + ', DefaultQuotaThreshold: ' + $value + ', DefaultQuotaLimit: ' + $value + ', FileSystemControlFlags: ' + $value }
        'query-volume-info-full-size'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsFullSizeInformation, Length: 1024, TotalAllocationUnits: ' + $value + ', CallerAvailableAllocationUnits: ' + $value + ', ActualAvailableAllocationUnits: ' + $value + ', SectorsPerAllocationUnit: ' + $value + ', BytesPerSector: ' + $value }
        'query-volume-info-object-id'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsObjectIdInformation, Length: 1024, ObjectId: ' + $value + ', ExtendedInfo: [0-9A-F]{64}' + $cut }
        'query-volume-info-sector-size'  = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsSectorSizeInformation, Length: 1024, LogicalBytesPerSector: ' + $value + ', PhysicalBytesPerSectorForAtomicity: ' + $value + ', PhysicalBytesPerSectorForPerformance: ' + $value + ', FileSystemEffectivePhysicalBytesPerSectorForAtomicity: ' + $value + ', Flags: ' + $hex + ', ByteOffsetForSectorAlignment: ' + $value + ', ByteOffsetForPartitionAlignment: ' + $value }
        'query-volume-info-data-copy'    = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsDataCopyInformation, Length: 1024, NumberOfCopies: ' + $value }
        'query-volume-info-full-size-ex' = @{ Status = 'STATUS_SUCCESS'; Details = 'Class: FileFsFullSizeInformationEx, Length: 1024, ActualTotalAllocationUnits: ' + $value + ', ActualAvailableAllocationUnits: ' + $value + ', ActualPoolUnavailableAllocationUnits: ' + $value + ', CallerTotalAllocationUnits: ' + $value + ', CallerAvailableAllocationUnits: ' + $value + ', CallerPoolUnavailableAllocationUnits: ' + $value + ', UsedAllocationUnits: ' + $value + ', TotalReservedAllocationUnits: ' + $value + ', VolumeStorageReserveAllocationUnits: ' + $value + ', AvailableCommittedAllocationUnits: ' + $value + ', PoolAvailableAllocationUnits: ' + $value + ', SectorsPerAllocationUnit: ' + $value + ', BytesPerSector: ' + $value }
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
        'query-directory-info-oversized'        = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, 1: \., 2: \.\., 3: entry1, 4: entry2, 5: entry3, 6: entry4, 7: entry5, ' + $cut }
        'query-directory-info-single'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, Return Single Entry, 1: \.' }
        'query-directory-info-filter'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_QUERY_DIRECTORY';            Details = 'Class: FileDirectoryInformation, Length: 4096, Filter: entry\*, 1: entry1' }
        'notify-directory'                      = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY';    Details = 'Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-watch-tree'           = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY';    Details = 'Length: 4096, Watch Tree, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-ex-extended'          = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX'; Details = 'Class: DirectoryNotifyExtendedInformation, Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
        'notify-directory-ex-full'              = @{ Status = 'STATUS_SUCCESS'; Minor = 'IRP_MN_NOTIFY_CHANGE_DIRECTORY_EX'; Details = 'Class: DirectoryNotifyFullInformation, Length: 4096, Filter: FILE_NOTIFY_CHANGE_FILE_NAME, 1: Action: Added, FileName: entry1' }
    }
}

$lines = @(Get-Content -LiteralPath $TracePath -Encoding UTF8)
$columns = $lines[0] -split ';'
$checkCount = 0
$failedCount = 0

foreach ($major in $checks.Keys) {

    foreach ($name in $checks[$major].Keys) {
        $patterns = @{ Major = $major } + $checks[$major][$name]

        if (-not $patterns.ContainsKey('Name')) {
            $patterns.Name = $any + '\\MiniMonTest\.tmp\\' + $name
        }

        $checkCount++
        $missing = @($patterns.Keys | Where-Object { $_ -notin $columns })

        if ($missing) {
            Write-Host "FAIL: $name, the header has no $($missing -join ', ') column"
            $failedCount++

            continue
        }

        $columnPatterns = foreach ($column in $columns) {

            if ($patterns.ContainsKey($column)) {
                $patterns[$column]
            }
            else {
                $any
            }

        }

        $recordPattern = '^' + ($columnPatterns -join ';') + '$'

        if ($lines -cmatch $recordPattern) {
            Write-Host "PASS: $name"
        }
        else {
            Write-Host "FAIL: $name"
            $failedCount++
        }

    }

}

Write-Host "Checks: $checkCount, failed: $failedCount"

if ($failedCount) {

    exit 1
}

exit 0
