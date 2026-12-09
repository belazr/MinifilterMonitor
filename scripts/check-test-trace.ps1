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

# what the record of each operation of the test executable must show, grouped by the major of the record
$checks = [ordered]@{
    'IRP_MJ_CREATE' = [ordered]@{
        'create-new'           = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'Disposition: Create, ' + $any + 'OpenResult: Created' }
        'create-open-missing'  = @{ Status = 'STATUS_OBJECT_NAME_NOT_FOUND'; Details = $any + 'Disposition: Open, ' + $any }
        'create-ea'            = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'OpenResult: Created, EaLength: 24, 1: EaName: MINIMON, EaValueLength: 8, EaValue: 0000000000000000' }
        'create-ea-oversized'  = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'OpenResult: Created, EaLength: 1040, 1: EaName: MINIMON, EaValueLength: 1024, EaValue: 0{64}' + $cut }
        'create-impersonating' = @{ Status = 'STATUS_SUCCESS';               Details = $any + 'Impersonating: ' + $value + ', OpenResult: Created' }
        # NTFS completes this create at the mount point before a file is opened, so the record has a tag and no OpenResult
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
}

$lines = @(Get-Content -LiteralPath $TracePath -Encoding UTF8)
$columns = $lines[0] -split ';'
$checkCount = 0
$failedCount = 0

foreach ($major in $checks.Keys) {

    foreach ($name in $checks[$major].Keys) {
        $tested = @{ Major = $major } + $checks[$major][$name]

        if (-not $tested.ContainsKey('Name')) {
            $tested.Name = $any + '\\MiniMonTest\.tmp\\' + $name
        }

        $record = '^'

        foreach ($column in $columns) {

            if ($tested.ContainsKey($column)) {
                $record += $tested[$column]
            }
            else {
                $record += $any
            }

            $record += ';'
        }

        $record = $record.Remove($record.Length - 1) + '$'
        $checkCount++
        $missing = @($tested.Keys | Where-Object { $_ -notin $columns })

        if ($missing) {
            Write-Host "FAIL: $name, the header has no $($missing -join ', ') column"
            $failedCount++
        }
        elseif ($lines -cmatch $record) {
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
