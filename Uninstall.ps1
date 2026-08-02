[CmdletBinding()]
param()

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

if ($env:OS -ne 'Windows_NT') {
    throw 'Uninstall.ps1 must run on Windows.'
}

$localAppData = [Environment]::GetFolderPath('LocalApplicationData')
$installDirectory = Join-Path $localAppData 'Programs\VaultAutoUnlock'
$uninstaller = Join-Path $installDirectory 'unins000.exe'
if (-not (Test-Path -LiteralPath $uninstaller -PathType Leaf)) {
    throw (
        'The current-user Vault Auto Unlock uninstaller was not found. ' +
        'Use Windows Settings > Apps > Installed apps if the install directory changed.'
    )
}

Write-Host (
    'Starting the standard uninstaller. Removing settings, the plaintext password, ' +
    'and status data is checked by default; clear that checkbox to retain them.'
)
$process = Start-Process -FilePath $uninstaller -Wait -PassThru
if ($process.ExitCode -ne 0) {
    throw "Uninstaller exited with code $($process.ExitCode)."
}
