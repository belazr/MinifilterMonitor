param(
    [Parameter(Mandatory)]
    [string]$TracePath
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $TracePath -PathType Leaf)) {
    Write-Host 'Trace not found'

    exit 1
}

$lines = Get-Content -LiteralPath $TracePath -Encoding UTF8
$checkCount = 0
$failedCount = 0

Write-Host "Checks: $checkCount, failed: $failedCount"

if ($failedCount) {

    exit 1
}

exit 0
