[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$StagingPath,

    [string]$EvidencePath,

    [switch]$RequireAuthenticode,

    [string]$ExpectedPublisherThumbprint,

    [string]$ExpectedPublisherSubject,

    [string[]]$FirstPartyRelativePath = @('VaultAutoUnlock.exe'),

    [string]$ManifestPath,

    [string]$DumpbinPath,

    [string]$MtPath,

    [string]$SourceManifestPath
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($null -eq ('VaultAutoUnlock.ReleaseTrust.FinalPathResolver' -as [type])) {
    Add-Type -Language CSharp -TypeDefinition @'
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace VaultAutoUnlock.ReleaseTrust
{
    public static class FinalPathResolver
    {
        private const uint FileShareRead = 0x00000001;
        private const uint FileShareWrite = 0x00000002;
        private const uint FileShareDelete = 0x00000004;
        private const uint OpenExisting = 3;
        private const uint FileFlagBackupSemantics = 0x02000000;

        [DllImport(
            "kernel32.dll",
            CharSet = CharSet.Unicode,
            ExactSpelling = true,
            SetLastError = true)]
        private static extern SafeFileHandle CreateFileW(
            string fileName,
            uint desiredAccess,
            uint shareMode,
            IntPtr securityAttributes,
            uint creationDisposition,
            uint flagsAndAttributes,
            IntPtr templateFile
        );

        [DllImport(
            "kernel32.dll",
            CharSet = CharSet.Unicode,
            ExactSpelling = true,
            SetLastError = true)]
        private static extern uint GetFinalPathNameByHandleW(
            SafeFileHandle file,
            StringBuilder path,
            uint pathLength,
            uint flags
        );

        public static string ResolveDirectory(string path)
        {
            using (SafeFileHandle handle = CreateFileW(
                path,
                0,
                FileShareRead | FileShareWrite | FileShareDelete,
                IntPtr.Zero,
                OpenExisting,
                FileFlagBackupSemantics,
                IntPtr.Zero))
            {
                if (handle.IsInvalid)
                {
                    throw new Win32Exception(
                        Marshal.GetLastWin32Error(),
                        "Could not open directory for final-path resolution."
                    );
                }

                int capacity = 512;
                while (true)
                {
                    StringBuilder buffer = new StringBuilder(capacity);
                    uint length = GetFinalPathNameByHandleW(
                        handle,
                        buffer,
                        (uint)buffer.Capacity,
                        0
                    );
                    if (length == 0)
                    {
                        throw new Win32Exception(
                            Marshal.GetLastWin32Error(),
                            "Could not resolve the directory's final path."
                        );
                    }
                    if (length < buffer.Capacity)
                    {
                        return buffer.ToString();
                    }
                    capacity = checked((int)length + 1);
                }
            }
        }
    }
}
'@
}

function Get-NormalizedComparisonPath {
    param([Parameter(Mandatory = $true)] [string]$Path)

    $fullPath = [IO.Path]::GetFullPath($Path)
    $pathRoot = [IO.Path]::GetPathRoot($fullPath)
    if ($fullPath.Length -gt $pathRoot.Length) {
        $fullPath = $fullPath.TrimEnd('\', '/')
    }
    return $fullPath
}

function Test-PathAtOrWithinRoot {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$Path
    )

    $rootFullPath = Get-NormalizedComparisonPath $Root
    $candidate = Get-NormalizedComparisonPath $Path
    if ($candidate -eq $rootFullPath) {
        return $true
    }
    $rootPrefix = $rootFullPath
    if (-not $rootPrefix.EndsWith(
        [string][IO.Path]::DirectorySeparatorChar
    )) {
        $rootPrefix += [IO.Path]::DirectorySeparatorChar
    }
    return $candidate.StartsWith(
        $rootPrefix,
        [StringComparison]::OrdinalIgnoreCase
    )
}

function Get-FinalDirectoryPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    $directory = Resolve-RequiredPath $Path $Description 'Container'
    try {
        $finalPath = [VaultAutoUnlock.ReleaseTrust.FinalPathResolver]::ResolveDirectory(
            $directory
        )
    }
    catch {
        throw "$Description final-path resolution failed: $($_.Exception.Message)"
    }
    if ($finalPath.StartsWith('\\?\UNC\', [StringComparison]::OrdinalIgnoreCase)) {
        $finalPath = '\\' + $finalPath.Substring(8)
    }
    elseif ($finalPath.StartsWith('\\?\', [StringComparison]::OrdinalIgnoreCase)) {
        $finalPath = $finalPath.Substring(4)
    }
    return Get-NormalizedComparisonPath $finalPath
}

function Resolve-ExistingDirectoryAncestor {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    $current = Get-NormalizedComparisonPath $Path
    while (-not (Test-Path -LiteralPath $current)) {
        $parent = [IO.Path]::GetDirectoryName($current)
        if ([String]::IsNullOrWhiteSpace($parent) -or $parent -eq $current) {
            throw "$Description has no existing directory ancestor: $Path"
        }
        $current = Get-NormalizedComparisonPath $parent
    }
    if (-not (Test-Path -LiteralPath $current -PathType Container)) {
        throw "$Description ancestor is not a directory: $current"
    }
    return $current
}

function Get-ProjectedFinalDirectoryPath {
    param(
        [Parameter(Mandatory = $true)] [string]$ExistingAncestor,
        [Parameter(Mandatory = $true)] [string]$ExistingAncestorFinalPath,
        [Parameter(Mandatory = $true)] [string]$RequestedDirectory
    )

    $ancestor = Get-NormalizedComparisonPath $ExistingAncestor
    $requested = Get-NormalizedComparisonPath $RequestedDirectory
    if ($requested -eq $ancestor) {
        return Get-NormalizedComparisonPath $ExistingAncestorFinalPath
    }
    $ancestorPrefix = $ancestor
    if (-not $ancestorPrefix.EndsWith(
        [string][IO.Path]::DirectorySeparatorChar
    )) {
        $ancestorPrefix += [IO.Path]::DirectorySeparatorChar
    }
    if (-not $requested.StartsWith(
        $ancestorPrefix,
        [StringComparison]::OrdinalIgnoreCase
    )) {
        throw "Evidence directory escaped its existing ancestor: $requested"
    }
    $relative = $requested.Substring($ancestorPrefix.Length)
    return Get-NormalizedComparisonPath (
        Join-Path $ExistingAncestorFinalPath $relative
    )
}

function Assert-FinalPathOutsideRoot {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    if (Test-PathAtOrWithinRoot $Root $Path) {
        throw "$Description resolves inside the staging directory: $Path"
    }
}

function Resolve-RequiredPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description,
        [ValidateSet('Leaf', 'Container')] [string]$PathType = 'Leaf'
    )

    $resolved = [IO.Path]::GetFullPath($Path)
    if (-not (Test-Path -LiteralPath $resolved -PathType $PathType)) {
        throw "$Description was not found: $resolved"
    }
    return $resolved
}

function Resolve-OptionalCommand {
    param(
        [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Name,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    if (-not [String]::IsNullOrWhiteSpace($Path)) {
        return Resolve-RequiredPath $Path $Description
    }

    $command = Get-Command $Name -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($null -eq $command) {
        throw "$Description was not found. Load the Visual Studio developer environment first."
    }
    return $command.Source
}

function Get-RelativePayloadPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$Path
    )

    $prefix = $Root.TrimEnd('\', '/') + [IO.Path]::DirectorySeparatorChar
    if (-not $Path.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "Payload path escaped the staging directory: $Path"
    }
    return $Path.Substring($prefix.Length).Replace('\', '/')
}

function Assert-SafeRelativePath {
    param([Parameter(Mandatory = $true)] [string]$Path)

    if ([String]::IsNullOrWhiteSpace($Path) -or
        [IO.Path]::IsPathRooted($Path) -or
        $Path -match '^[\\/]{2}' -or
        $Path -match '(^|[\\/])\.\.([\\/]|$)' -or
        $Path.Contains(':')) {
        throw "Manifest contains an unsafe relative path: $Path"
    }
}

function Assert-PathWithinRoot {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    $rootFullPath = [IO.Path]::GetFullPath($Root).TrimEnd('\', '/')
    $candidate = [IO.Path]::GetFullPath($Path)
    $rootPrefix = $rootFullPath + [IO.Path]::DirectorySeparatorChar
    if ($candidate -ne $rootFullPath -and
        -not $candidate.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "$Description escaped the staging directory: $candidate"
    }
    return $candidate
}

function Assert-PathOutsideRoot {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    $rootFullPath = [IO.Path]::GetFullPath($Root).TrimEnd('\', '/')
    $candidate = [IO.Path]::GetFullPath($Path)
    $rootPrefix = $rootFullPath + [IO.Path]::DirectorySeparatorChar
    if ($candidate -eq $rootFullPath -or
        $candidate.StartsWith($rootPrefix, [StringComparison]::OrdinalIgnoreCase)) {
        throw "$Description must be outside the staging directory: $candidate"
    }
    return $candidate
}

function Resolve-SafePayloadPath {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [string]$RelativePath,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    Assert-SafeRelativePath $RelativePath
    $combined = Join-Path $Root $RelativePath
    return Assert-PathWithinRoot $Root $combined $Description
}

function Assert-NoDirectoryReparsePoints {
    param([Parameter(Mandatory = $true)] [string]$Root)

    $pending = [Collections.Generic.Queue[string]]::new()
    $pending.Enqueue([IO.Path]::GetFullPath($Root))
    while ($pending.Count -ne 0) {
        $current = $pending.Dequeue()
        $directory = Get-Item -Force -LiteralPath $current
        if (($directory.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Staging contains a directory reparse point: $current"
        }
        foreach ($child in Get-ChildItem -Force -LiteralPath $current -Directory) {
            if (($child.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
                throw "Staging contains a directory reparse point: $($child.FullName)"
            }
            $pending.Enqueue($child.FullName)
        }
    }
}

function Test-FileSystemWithoutAlternateDataStreams {
    param([Parameter(Mandatory = $true)] [string]$Path)

    try {
        $root = [IO.Path]::GetPathRoot([IO.Path]::GetFullPath($Path))
        if ([String]::IsNullOrWhiteSpace($root)) {
            return $false
        }
        $drive = [IO.DriveInfo]::new($root)
        if (-not $drive.IsReady) {
            return $false
        }
        return $drive.DriveFormat -in @('FAT', 'FAT32', 'exFAT')
    }
    catch {
        return $false
    }
}

function Assert-NoAlternateDataStreams {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Description
    )

    try {
        $streams = @(
            Get-Item -Force -LiteralPath $Path -Stream '*' -ErrorAction Stop
        )
    }
    catch [ComponentModel.Win32Exception] {
        if ($_.Exception.NativeErrorCode -eq 87 -and
            (Test-FileSystemWithoutAlternateDataStreams $Path)) {
            return
        }
        throw (
            "$Description alternate data stream inspection failed: " +
            $_.Exception.Message
        )
    }
    $alternate = @($streams | Where-Object { [string]$_.Stream -ne ':$DATA' })
    if ($alternate.Count -ne 0) {
        throw (
            "$Description contains an alternate data stream: " +
            (($alternate | ForEach-Object { [string]$_.Stream }) -join ', ')
        )
    }
}

function Get-ManifestEntries {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Root
    )

    $manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath $Path |
        ConvertFrom-Json
    if ($manifest.schemaVersion -ne 1) {
        throw "Unsupported payload manifest schema: $($manifest.schemaVersion)"
    }
    $entries = @($manifest.files)
    if ($entries.Count -eq 0) {
        throw 'payload-manifest.json contains no files.'
    }

    $seen = [Collections.Generic.HashSet[string]]::new(
        [StringComparer]::OrdinalIgnoreCase
    )
    foreach ($entry in $entries) {
        Assert-SafeRelativePath ([string]$entry.path)
        if (-not $seen.Add([string]$entry.path)) {
            throw "payload-manifest.json contains duplicate path: $($entry.path)"
        }
        if ($entry.bytes -isnot [ValueType] -or [int64]$entry.bytes -lt 0) {
            throw "payload-manifest.json has invalid byte count: $($entry.path)"
        }
        if ([string]$entry.sha256 -notmatch '^[0-9A-Fa-f]{64}$') {
            throw "payload-manifest.json has invalid SHA-256: $($entry.path)"
        }
        $resolved = Resolve-SafePayloadPath `
            $Root `
            ([string]$entry.path) `
            "Manifest path '$($entry.path)'"
        if (-not (Test-Path -LiteralPath $resolved -PathType Leaf)) {
            throw "Manifest file is missing from staging: $($entry.path)"
        }
        $actual = Get-Item -LiteralPath $resolved
        if (($actual.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Manifest file must not be a reparse point: $($entry.path)"
        }
        if ($actual.Length -ne [int64]$entry.bytes) {
            throw "Manifest byte count mismatch: $($entry.path)"
        }
        $hash = (Get-FileHash -LiteralPath $resolved -Algorithm SHA256).Hash
        if ($hash -ine [string]$entry.sha256) {
            throw "Manifest SHA-256 mismatch: $($entry.path)"
        }
    }
    return $entries
}

function Assert-ManifestMatchesDirectory {
    param(
        [Parameter(Mandatory = $true)] [string]$Root,
        [Parameter(Mandatory = $true)] [object[]]$Entries,
        [Parameter(Mandatory = $true)] [string]$ManifestPath
    )

    $expected = [Collections.Generic.HashSet[string]]::new(
        [StringComparer]::OrdinalIgnoreCase
    )
    foreach ($entry in $Entries) {
        [void]$expected.Add([string]$entry.path)
    }
    $actual = [Collections.Generic.HashSet[string]]::new(
        [StringComparer]::OrdinalIgnoreCase
    )
    foreach ($file in Get-ChildItem -Force -LiteralPath $Root -File -Recurse) {
        $relative = Get-RelativePayloadPath $Root $file.FullName
        if ($relative -eq (Get-RelativePayloadPath $Root $ManifestPath)) {
            continue
        }
        if (($file.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
            throw "Staging contains a reparse point: $relative"
        }
        [void]$actual.Add($relative)
    }
    $missing = @($expected | Where-Object { -not $actual.Contains($_) })
    $unexpected = @($actual | Where-Object { -not $expected.Contains($_) })
    if ($missing.Count -ne 0 -or $unexpected.Count -ne 0) {
        throw (
            'payload-manifest.json does not describe exactly the staging files. ' +
            "Missing: $($missing -join ', '); unexpected: $($unexpected -join ', ')"
        )
    }
}

function Get-AuthenticodeEvidence {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [bool]$Required,
        [string]$PublisherThumbprint,
        [string]$PublisherSubject
    )

    $signature = Get-AuthenticodeSignature -LiteralPath $Path
    $signerProperty = $signature.PSObject.Properties['SignerCertificate']
    $timestampProperty = $signature.PSObject.Properties['TimeStamperCertificate']
    $signer = if ($null -ne $signerProperty) { $signerProperty.Value } else { $null }
    $timestamp = if ($null -ne $timestampProperty) { $timestampProperty.Value } else { $null }
    $status = [string]$signature.Status
    $evidence = [ordered]@{
        path = $Path
        status = $status
        required = $Required
        signerSubject = if ($null -ne $signer) { $signer.Subject } else { $null }
        signerThumbprint = if ($null -ne $signer) { $signer.Thumbprint } else { $null }
        timestamped = ($null -ne $timestamp)
        timestampSubject = if ($null -ne $timestamp) { $timestamp.Subject } else { $null }
    }

    if (-not $Required) {
        return $evidence
    }
    if ($status -ne 'Valid' -or $null -eq $signer) {
        throw "First-party file is not Authenticode-valid: $Path (status $status)"
    }
    if ([String]::IsNullOrWhiteSpace($PublisherThumbprint) -and
        [String]::IsNullOrWhiteSpace($PublisherSubject)) {
        throw 'Strict Authenticode validation requires ExpectedPublisherThumbprint or ExpectedPublisherSubject.'
    }
    if (-not [String]::IsNullOrWhiteSpace($PublisherThumbprint) -and
        $signer.Thumbprint -ne $PublisherThumbprint.Replace(' ', '').ToUpperInvariant()) {
        throw "Unexpected Authenticode publisher thumbprint for ${Path}: $($signer.Thumbprint)"
    }
    if (-not [String]::IsNullOrWhiteSpace($PublisherSubject) -and
        $signer.Subject -ne $PublisherSubject) {
        throw "Unexpected Authenticode publisher subject for ${Path}: $($signer.Subject)"
    }
    if ($null -eq $timestamp) {
        throw "First-party file has no trusted Authenticode timestamp: $Path"
    }

    foreach ($certificate in @($signer, $timestamp)) {
        $chain = [Security.Cryptography.X509Certificates.X509Chain]::new()
        try {
            if (-not $chain.Build($certificate)) {
                throw "Certificate chain validation failed for ${Path}: $($certificate.Subject)"
            }
        }
        finally {
            $chain.Dispose()
        }
    }
    return $evidence
}

function Get-PeDependencies {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Dumpbin
    )

    $lines = @(& $Dumpbin '/DEPENDENTS' $Path 2>&1)
    if ($LASTEXITCODE -ne 0) {
        throw "dumpbin dependency inspection failed for $Path"
    }
    return @(
        $lines |
            ForEach-Object {
                if ($_ -match '^\s+([A-Za-z0-9_.-]+\.dll)\s*$') {
                    $Matches[1].ToLowerInvariant()
                }
            } |
            Sort-Object -Unique
    )
}

function Test-SystemDll {
    param([Parameter(Mandatory = $true)] [string]$Name)

    if ($Name -like 'api-ms-win-*' -or $Name -like 'ext-ms-win-*') {
        return $true
    }
    $systemRoot = [Environment]::GetFolderPath('Windows')
    return (
        (Test-Path -LiteralPath (Join-Path $systemRoot "System32\$Name") -PathType Leaf) -or
        (Test-Path -LiteralPath (Join-Path $systemRoot "SysWOW64\$Name") -PathType Leaf)
    )
}

function Assert-Permissions {
    param([Parameter(Mandatory = $true)] [string]$Path)

    $acl = Get-Acl -LiteralPath $Path
    $broadWrite = @(
        $acl.Access | Where-Object {
            $_.AccessControlType -eq 'Allow' -and
            $_.IdentityReference -match '(?i)(^|\\)(Everyone|Users)$' -and
            $_.FileSystemRights.ToString() -match '(?i)(Write|Modify|FullControl|Delete)'
        }
    )
    if ($broadWrite.Count -ne 0) {
        throw "Release code is writable by a broad Windows principal: $Path"
    }
}

function Read-EmbeddedManifest {
    param(
        [Parameter(Mandatory = $true)] [string]$Path,
        [Parameter(Mandatory = $true)] [string]$Mt
    )

    $output = Join-Path ([IO.Path]::GetTempPath()) ("opa-manifest-{0}.xml" -f [Guid]::NewGuid())
    try {
        & $Mt "-inputresource:$Path;#1" "-out:$output" | Out-Null
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $output -PathType Leaf)) {
            throw "mt.exe could not extract the embedded manifest from $Path"
        }
        [xml](Get-Content -Raw -Encoding UTF8 -LiteralPath $output)
    }
    finally {
        if (Test-Path -LiteralPath $output) {
            Remove-Item -LiteralPath $output -Force
        }
    }
}

$root = Resolve-RequiredPath $StagingPath 'Windows staging directory' 'Container'
Assert-NoDirectoryReparsePoints $root
if ([String]::IsNullOrWhiteSpace($ManifestPath)) {
    $ManifestPath = Join-Path $root 'payload-manifest.json'
}
$manifest = Resolve-RequiredPath $ManifestPath 'payload manifest'
$manifest = Assert-PathWithinRoot $root $manifest 'Payload manifest'
$manifestItem = Get-Item -Force -LiteralPath $manifest
if (($manifestItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
    throw "Payload manifest must not be a reparse point: $manifest"
}
Assert-NoAlternateDataStreams $manifest 'Payload manifest'
if ([String]::IsNullOrWhiteSpace($EvidencePath)) {
    $EvidencePath = Join-Path ([IO.Path]::GetDirectoryName($root)) 'release-trust-audit.json'
}
$EvidencePath = Assert-PathOutsideRoot $root $EvidencePath 'Release trust evidence'
$rootFinalPath = Get-FinalDirectoryPath $root 'Windows staging directory'
$evidenceFileName = [IO.Path]::GetFileName($EvidencePath)
if ([String]::IsNullOrWhiteSpace($evidenceFileName) -or
    $evidenceFileName.Contains(':')) {
    throw "Release trust evidence must be a regular file name: $EvidencePath"
}
$evidenceDirectory = [IO.Path]::GetDirectoryName($EvidencePath)
if ([String]::IsNullOrWhiteSpace($evidenceDirectory)) {
    throw "Release trust evidence has no parent directory: $EvidencePath"
}
$existingEvidenceAncestor = Resolve-ExistingDirectoryAncestor `
    $evidenceDirectory `
    'Release trust evidence directory'
$existingEvidenceAncestorFinalPath = Get-FinalDirectoryPath `
    $existingEvidenceAncestor `
    'Release trust evidence ancestor'
$projectedEvidenceDirectoryFinalPath = Get-ProjectedFinalDirectoryPath `
    $existingEvidenceAncestor `
    $existingEvidenceAncestorFinalPath `
    $evidenceDirectory
Assert-FinalPathOutsideRoot `
    $rootFinalPath `
    $projectedEvidenceDirectoryFinalPath `
    'Release trust evidence directory'
New-Item -ItemType Directory -Path $evidenceDirectory -Force | Out-Null
$evidenceDirectory = Resolve-RequiredPath `
    $evidenceDirectory `
    'Release trust evidence directory' `
    'Container'
$evidenceDirectoryFinalPath = Get-FinalDirectoryPath `
    $evidenceDirectory `
    'Release trust evidence directory'
Assert-FinalPathOutsideRoot `
    $rootFinalPath `
    $evidenceDirectoryFinalPath `
    'Release trust evidence directory'
$evidenceDirectory = $evidenceDirectoryFinalPath
$EvidencePath = Join-Path $evidenceDirectory $evidenceFileName
if (Test-Path -LiteralPath $EvidencePath) {
    if (-not (Test-Path -LiteralPath $EvidencePath -PathType Leaf)) {
        throw "Release trust evidence path is not a file: $EvidencePath"
    }
    $evidenceItem = Get-Item -Force -LiteralPath $EvidencePath
    if (($evidenceItem.Attributes -band [IO.FileAttributes]::ReparsePoint) -ne 0) {
        throw "Release trust evidence must not be a reparse point: $EvidencePath"
    }
    Assert-NoAlternateDataStreams $EvidencePath 'Existing release trust evidence'
}

$entries = Get-ManifestEntries $manifest $root
Assert-ManifestMatchesDirectory $root $entries $manifest

foreach ($forbidden in @('settings.ini', 'last-status.txt')) {
    if (Test-Path -LiteralPath (Join-Path $root $forbidden)) {
        throw "Staging contains runtime data: $forbidden"
    }
}
$payloadFiles = @(Get-ChildItem -Force -LiteralPath $root -File -Recurse |
    Where-Object { $_.FullName -ine $manifest })
foreach ($payloadFile in $payloadFiles) {
    Assert-NoAlternateDataStreams $payloadFile.FullName `
        "Payload file '$($payloadFile.FullName)'"
}
$forbiddenBuildFiles = @(
    $payloadFiles | Where-Object { $_.Extension.ToLowerInvariant() -in @('.exp', '.ilk', '.lib', '.pdb') }
)
if ($forbiddenBuildFiles.Count -ne 0) {
    throw "Staging contains build-only files: $($forbiddenBuildFiles.Name -join ', ')"
}

$firstPartyFiles = @()
foreach ($relative in $FirstPartyRelativePath) {
    $path = Resolve-SafePayloadPath `
        $root `
        $relative `
        "First-party payload '$relative'"
    $path = Resolve-RequiredPath $path "First-party payload '$relative'"
    if ([IO.Path]::GetExtension($path).ToLowerInvariant() -notin @('.exe', '.dll')) {
        throw "First-party path must be an EXE or DLL: $relative"
    }
    $firstPartyFiles += $path
}

$peFiles = @($payloadFiles | Where-Object {
    $_.Extension.ToLowerInvariant() -in @('.exe', '.dll')
})
$executableFiles = @($payloadFiles | Where-Object {
    $_.Extension.ToLowerInvariant() -eq '.exe'
})
if (@($executableFiles | Where-Object Name -eq 'VaultAutoUnlock.exe').Count -ne 1) {
    throw 'Staging must contain exactly one VaultAutoUnlock.exe.'
}

$dumpbin = Resolve-OptionalCommand $DumpbinPath 'dumpbin.exe' 'dumpbin.exe'
$mt = Resolve-OptionalCommand $MtPath 'mt.exe' 'mt.exe'
$dependencyEvidence = @()
foreach ($peFile in $firstPartyFiles) {
    foreach ($dependency in Get-PeDependencies $peFile $dumpbin) {
        $bundled = @(Get-ChildItem -Force -LiteralPath $root -File -Recurse |
            Where-Object { $_.Name -ieq $dependency })
        $system = Test-SystemDll $dependency
        if ($bundled.Count -eq 0 -and -not $system) {
            throw "Unresolved PE dependency '$dependency' for $peFile"
        }
        $dependencyEvidence += [ordered]@{
            owner = (Get-RelativePayloadPath $root $peFile)
            name = $dependency
            resolution = if ($bundled.Count -ne 0) { 'staging' } else { 'system' }
            paths = @($bundled | ForEach-Object { Get-RelativePayloadPath $root $_.FullName })
        }
    }
}

$embeddedXml = Read-EmbeddedManifest $firstPartyFiles[0] $mt
$executionNodes = @($embeddedXml.SelectNodes("//*[local-name()='requestedExecutionLevel']"))
if ($executionNodes.Count -ne 1 -or
    $executionNodes[0].level -ne 'asInvoker' -or
    $executionNodes[0].uiAccess -ne 'false') {
    throw 'Embedded application manifest must request asInvoker with uiAccess=false.'
}

$sourceManifestHash = $null
if (-not [String]::IsNullOrWhiteSpace($SourceManifestPath)) {
    $sourceManifest = Resolve-RequiredPath $SourceManifestPath 'source application manifest'
    Assert-NoAlternateDataStreams $sourceManifest 'Source application manifest'
    $sourceManifestHash = (Get-FileHash -LiteralPath $sourceManifest -Algorithm SHA256).Hash
}

$signatureEvidence = @()
foreach ($firstPartyFile in $firstPartyFiles) {
    Assert-Permissions $firstPartyFile
    $signatureEvidence += Get-AuthenticodeEvidence `
        -Path $firstPartyFile `
        -Required $RequireAuthenticode.IsPresent `
        -PublisherThumbprint $ExpectedPublisherThumbprint `
        -PublisherSubject $ExpectedPublisherSubject
}

$report = [ordered]@{
    schemaVersion = 1
    platform = 'Windows'
    stagingPath = $root
    generatedAtUtc = [DateTime]::UtcNow.ToString('o')
    authenticodeRequired = $RequireAuthenticode.IsPresent
    publisherThumbprint = if ([String]::IsNullOrWhiteSpace($ExpectedPublisherThumbprint)) { $null } else { $ExpectedPublisherThumbprint.Replace(' ', '').ToUpperInvariant() }
    publisherSubject = if ([String]::IsNullOrWhiteSpace($ExpectedPublisherSubject)) { $null } else { $ExpectedPublisherSubject }
    sourceManifestSha256 = $sourceManifestHash
    payloadManifest = [ordered]@{
        path = (Get-RelativePayloadPath $root $manifest)
        sha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash
        fileCount = $entries.Count
    }
    files = @($entries)
    firstPartyFiles = @($firstPartyFiles | ForEach-Object { Get-RelativePayloadPath $root $_ })
    signatures = @($signatureEvidence)
    dependencies = @($dependencyEvidence)
    embeddedManifest = [ordered]@{
        requestedExecutionLevel = [string]$executionNodes[0].level
        uiAccess = [string]$executionNodes[0].uiAccess
    }
    securitySoftwareNote = 'Evidence lowers false-positive risk; it is not a universal guarantee that every scanner will allow the artifact.'
}

$writeEvidenceDirectoryFinalPath = Get-FinalDirectoryPath `
    $evidenceDirectory `
    'Release trust evidence directory before report write'
Assert-FinalPathOutsideRoot `
    $rootFinalPath `
    $writeEvidenceDirectoryFinalPath `
    'Release trust evidence directory before report write'
if ($writeEvidenceDirectoryFinalPath -ine $evidenceDirectory) {
    throw 'Release trust evidence directory changed during the audit.'
}
$temporaryEvidencePath = Join-Path `
    $evidenceDirectory `
    ('.opa-release-trust-{0}.tmp' -f [Guid]::NewGuid())
try {
    $report | ConvertTo-Json -Depth 12 |
        Set-Content -LiteralPath $temporaryEvidencePath -Encoding UTF8
    Move-Item -LiteralPath $temporaryEvidencePath -Destination $EvidencePath -Force
}
finally {
    if (Test-Path -LiteralPath $temporaryEvidencePath) {
        Remove-Item -LiteralPath $temporaryEvidencePath -Force
    }
}

$signatureMode = if ($RequireAuthenticode) { 'strict Authenticode/timestamp' } else { 'signature recorded; not enforced' }
Write-Output "Windows release audit passed ($signatureMode): $EvidencePath"
