[CmdletBinding()]
param(
    [string]$RepositoryRoot
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ([String]::IsNullOrWhiteSpace($RepositoryRoot)) {
    $RepositoryRoot = Join-Path $PSScriptRoot '..'
}

$root = [IO.Path]::GetFullPath($RepositoryRoot)
$auditPath = Join-Path $root 'scripts\audit_windows_release.ps1'
$buildPath = Join-Path $root 'Build.ps1'
$documentationPath = Join-Path $root 'docs\windows-build.md'
foreach ($path in @($auditPath, $buildPath, $documentationPath)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Release trust contract input was not found: $path"
    }
}

$audit = Get-Content -Raw -Encoding UTF8 -LiteralPath $auditPath
$build = Get-Content -Raw -Encoding UTF8 -LiteralPath $buildPath
$documentation = Get-Content -Raw -Encoding UTF8 -LiteralPath $documentationPath

function Assert-Contains {
    param(
        [Parameter(Mandatory = $true)] [string]$Text,
        [Parameter(Mandatory = $true)] [string]$Pattern,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    if ($Text -notmatch $Pattern) {
        throw "Release trust contract is missing $Description. Pattern: $Pattern"
    }
}

function Assert-NotContains {
    param(
        [Parameter(Mandatory = $true)] [string]$Text,
        [Parameter(Mandatory = $true)] [string]$Pattern,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    if ($Text -match $Pattern) {
        throw "Release trust contract contains $Description. Pattern: $Pattern"
    }
}

Assert-Contains $audit '\[switch\][\s\S]*\$RequireAuthenticode' 'strict Authenticode switch'
Assert-Contains $audit '\$ExpectedPublisherThumbprint' 'explicit publisher thumbprint input'
Assert-Contains $audit '\$ExpectedPublisherSubject' 'explicit publisher subject input'
Assert-Contains $audit 'TimeStamperCertificate' 'trusted timestamp inspection'
Assert-Contains $audit 'X509Chain' 'certificate chain validation'
Assert-Contains $audit 'Get-FileHash.*SHA256' 'payload hash verification'
Assert-Contains $audit 'payload-manifest\.json' 'payload manifest verification'
Assert-Contains $audit '\[IO\.Path\]::IsPathRooted' 'rooted and UNC path rejection'
Assert-Contains $audit ([regex]::Escape('(^|[\\/])\.\.([\\/]|$)')) 'mixed-separator traversal rejection'
Assert-Contains $audit 'Assert-PathWithinRoot' 'resolved staging containment verification'
Assert-Contains $audit 'StartsWith\(\$rootPrefix, \[StringComparison\]::OrdinalIgnoreCase\)' 'canonical staging prefix comparison'
Assert-Contains $audit 'Assert-PathOutsideRoot' 'evidence isolation from staging'
Assert-Contains $audit 'Add-Type[\s\S]*CreateFileW[\s\S]*GetFinalPathNameByHandleW' 'handle-based final directory path resolution'
Assert-Contains $audit 'Get-FinalDirectoryPath[\s\S]*Assert-FinalPathOutsideRoot' 'final-path evidence containment verification'
Assert-Contains $audit '\$EvidencePath = Join-Path \$evidenceDirectory \$evidenceFileName' 'canonical evidence-directory write path'
Assert-Contains $audit 'evidence directory changed during the audit' 'pre-write evidence-directory identity recheck'
Assert-Contains $audit 'Assert-NoDirectoryReparsePoints' 'directory reparse-point traversal prevention'
Assert-Contains $audit 'Assert-NoAlternateDataStreams' 'NTFS alternate-data-stream rejection'
Assert-Contains $audit 'Get-Item -Force -LiteralPath \$Path -Stream' 'stream-aware payload enumeration'
Assert-Contains $audit 'NativeErrorCode\s+-eq\s+87' 'unsupported named-stream error handling'
Assert-Contains $audit "'FAT', 'FAT32', 'exFAT'" 'named-stream-free filesystem allowlist'
Assert-Contains $audit 'Where-Object\s*\{\s*\$_\.FullName\s+-ine\s+\$manifest\s*\}' 'actual manifest full-path exclusion'
Assert-Contains $audit 'Move-Item.*temporaryEvidencePath' 'separate temporary evidence replacement'
Assert-Contains $audit 'Get-ChildItem -Force' 'hidden payload enumeration'
Assert-Contains $audit 'requestedExecutionLevel' 'embedded permissions manifest verification'
Assert-Contains $audit 'Get-PeDependencies' 'PE dependency inventory'
Assert-NotContains $audit '\$peFile\.FullName' 'FileInfo access on a resolved first-party path string'
Assert-Contains $audit 'securitySoftwareNote' 'non-universal security software wording'

Assert-Contains $build '\$RequireReleaseTrust' 'Build.ps1 release trust switch'
Assert-Contains $build '-RequireAuthenticode' 'strict audit forwarding'
Assert-Contains $build '-ExpectedPublisherThumbprint' 'publisher identity forwarding'
Assert-Contains $build 'audit_windows_release\.ps1' 'release audit invocation'
Assert-Contains $build 'ReleaseTrustEvidencePath' 'audit evidence path'
Assert-Contains $documentation 'alternate data streams attached to\s+files are rejected' 'file-scoped ADS documentation'
Assert-Contains $documentation 'does not treat `Move-Item` as an atomic-write guarantee' 'non-atomic evidence replacement wording'

function Invoke-ExpectedAuditFailure {
    param(
        [Parameter(Mandatory = $true)] [string]$StagingPath,
        [Parameter(Mandatory = $true)] [string]$EvidencePath,
        [Parameter(Mandatory = $true)] [string]$ExpectedPattern
    )

    $failure = $null
    try {
        & $auditPath -StagingPath $StagingPath -EvidencePath $EvidencePath 2>&1 |
            Out-String | Out-Null
    }
    catch {
        $failure = $_
    }

    if ($null -eq $failure) {
        throw "Release audit unexpectedly accepted a test case that should match: $ExpectedPattern"
    }
    $message = ($failure | Out-String)
    if ($message -notmatch $ExpectedPattern) {
        throw "Release audit failed for the wrong reason. Expected '$ExpectedPattern'; got: $message"
    }
}

function Write-TestManifest {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [object[]]$Files
    )

    [ordered]@{ schemaVersion = 1; files = $Files } |
        ConvertTo-Json -Depth 5 |
        Set-Content -LiteralPath $Path -Encoding UTF8
}

$testRoot = Join-Path ([IO.Path]::GetTempPath()) (
    'opa-windows-release-contract-{0}' -f [Guid]::NewGuid()
)
New-Item -ItemType Directory -Path $testRoot | Out-Null
$evidenceJunction = $null
$payloadJunction = $null
try {
    $evidenceStage = Join-Path $testRoot 'evidence-in-stage'
    New-Item -ItemType Directory -Path $evidenceStage | Out-Null
    Set-Content -LiteralPath (Join-Path $evidenceStage 'payload-manifest.json') `
        -Value '{"schemaVersion":1,"files":[]}' -Encoding UTF8
    Invoke-ExpectedAuditFailure `
        $evidenceStage `
        (Join-Path $evidenceStage 'audit.json') `
        'outside the staging directory'

    foreach ($unsafePath in @('..\outside.exe', '../outside.exe', '\\server\share\payload.exe')) {
        $unsafeStage = Join-Path $testRoot ([Guid]::NewGuid().ToString())
        New-Item -ItemType Directory -Path $unsafeStage | Out-Null
        Write-TestManifest `
            (Join-Path $unsafeStage 'payload-manifest.json') `
            @([ordered]@{
                path = $unsafePath
                bytes = 0
                sha256 = ('0' * 64)
            })
        Invoke-ExpectedAuditFailure `
            $unsafeStage `
            (Join-Path $testRoot ([Guid]::NewGuid().ToString() + '.json')) `
            'unsafe relative path'
    }

    $adsStage = Join-Path $testRoot 'ads-stage'
    New-Item -ItemType Directory -Path $adsStage | Out-Null
    $adsPayload = Join-Path $adsStage 'payload.bin'
    Set-Content -LiteralPath $adsPayload -Value 'payload' -NoNewline -Encoding Ascii
    Write-TestManifest `
        (Join-Path $adsStage 'payload-manifest.json') `
        @([ordered]@{
            path = 'payload.bin'
            bytes = (Get-Item -LiteralPath $adsPayload).Length
            sha256 = (Get-FileHash -LiteralPath $adsPayload -Algorithm SHA256).Hash
        })
    Set-Content -LiteralPath $adsPayload -Stream 'audit-test' -Value 'hidden'
    Invoke-ExpectedAuditFailure `
        $adsStage `
        (Join-Path $testRoot 'ads-evidence.json') `
        'alternate data stream'

    $subdirManifestNameStage = Join-Path $testRoot 'subdir-manifest-name-stage'
    $subdirManifestNameDirectory = Join-Path $subdirManifestNameStage 'subdir'
    New-Item -ItemType Directory -Path $subdirManifestNameDirectory -Force |
        Out-Null
    $subdirManifestNamePayload = Join-Path `
        $subdirManifestNameDirectory `
        'payload-manifest.json'
    Set-Content -LiteralPath $subdirManifestNamePayload `
        -Value 'payload' -NoNewline -Encoding Ascii
    Write-TestManifest `
        (Join-Path $subdirManifestNameStage 'payload-manifest.json') `
        @([ordered]@{
            path = 'subdir/payload-manifest.json'
            bytes = (Get-Item -LiteralPath $subdirManifestNamePayload).Length
            sha256 = (Get-FileHash `
                -LiteralPath $subdirManifestNamePayload `
                -Algorithm SHA256
            ).Hash
        })
    Set-Content -LiteralPath $subdirManifestNamePayload `
        -Stream 'audit-test' -Value 'hidden'
    Invoke-ExpectedAuditFailure `
        $subdirManifestNameStage `
        (Join-Path $testRoot 'subdir-manifest-name-evidence.json') `
        'alternate data stream'

    $evidenceJunctionStage = Join-Path $testRoot 'evidence-junction-stage'
    New-Item -ItemType Directory -Path $evidenceJunctionStage | Out-Null
    Set-Content `
        -LiteralPath (Join-Path $evidenceJunctionStage 'payload-manifest.json') `
        -Value '{"schemaVersion":1,"files":[]}' `
        -Encoding UTF8
    $evidenceJunction = Join-Path $testRoot 'evidence-junction'
    New-Item -ItemType Junction -Path $evidenceJunction `
        -Target $evidenceJunctionStage | Out-Null
    Invoke-ExpectedAuditFailure `
        $evidenceJunctionStage `
        (Join-Path $evidenceJunction 'audit.json') `
        'resolves inside the staging directory'
    $junctionEvidenceLeaks = @(
        Get-ChildItem -Force -LiteralPath $evidenceJunctionStage -File |
            Where-Object {
                $_.Name -eq 'audit.json' -or
                $_.Name -like '.opa-release-trust-*.tmp'
            }
    )
    if ($junctionEvidenceLeaks.Count -ne 0) {
        throw 'Rejected evidence path wrote a temporary or final report into staging.'
    }

    $junctionStage = Join-Path $testRoot 'junction-stage'
    $junctionTarget = Join-Path $testRoot 'junction-target'
    New-Item -ItemType Directory -Path $junctionStage | Out-Null
    New-Item -ItemType Directory -Path $junctionTarget | Out-Null
    Set-Content -LiteralPath (Join-Path $junctionStage 'payload-manifest.json') `
        -Value '{"schemaVersion":1,"files":[]}' -Encoding UTF8
    $payloadJunction = Join-Path $junctionStage 'escape'
    New-Item -ItemType Junction -Path $payloadJunction -Target $junctionTarget |
        Out-Null
    Invoke-ExpectedAuditFailure `
        $junctionStage `
        (Join-Path $testRoot 'junction-evidence.json') `
        'directory reparse point'
}
finally {
    if ($null -ne $payloadJunction -and
        (Test-Path -LiteralPath $payloadJunction)) {
        [IO.Directory]::Delete($payloadJunction)
    }
    if ($null -ne $evidenceJunction -and
        (Test-Path -LiteralPath $evidenceJunction)) {
        [IO.Directory]::Delete($evidenceJunction)
    }
    Remove-Item -LiteralPath $testRoot -Recurse -Force
}

Write-Output 'Windows release trust contract passed.'
