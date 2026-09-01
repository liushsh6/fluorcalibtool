param(
    [Parameter(Mandatory = $true)]
    [string]$OutputPath
)

$ErrorActionPreference = "Stop"

$uri = "https://aka.ms/vs/17/release/vc_redist.x64.exe"
$directory = Split-Path -Parent $OutputPath

New-Item -ItemType Directory -Force -Path $directory | Out-Null

Write-Host "Downloading Microsoft Visual C++ 2015-2022 Redistributable (x64)..."
Invoke-WebRequest -Uri $uri -OutFile $OutputPath

$signature = Get-AuthenticodeSignature $OutputPath
if ($signature.Status -ne "Valid") {
    Remove-Item -Force -ErrorAction SilentlyContinue $OutputPath
    throw "VC_redist.x64.exe Authenticode signature is not valid: $($signature.Status)"
}

if (-not $signature.SignerCertificate -or
    $signature.SignerCertificate.Subject -notmatch "Microsoft Corporation") {
    Remove-Item -Force -ErrorAction SilentlyContinue $OutputPath
    throw "VC_redist.x64.exe is not signed by Microsoft Corporation."
}

Write-Host "=== VC++ Redistributable ==="
Get-Item $OutputPath | Select-Object FullName, Length, @{Name='FileVersion'; Expression={$_.VersionInfo.FileVersion}} | Format-List
Get-FileHash -Algorithm SHA256 $OutputPath | Format-List
