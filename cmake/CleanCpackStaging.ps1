$ErrorActionPreference = "Stop"

$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot ".."))
$stagingDirectory = Join-Path $projectRoot "build\windows-release\_CPack_Packages\win64\INNOSETUP"

if (-not (Test-Path -LiteralPath $stagingDirectory)) {
    exit 0
}

Write-Host "[INFO] Cleaning previous CPack staging directory:"
Write-Host "[INFO]   $stagingDirectory"

# If the previous staged application is still running, Windows keeps the EXE
# and its DLLs locked. Only stop processes whose executable is physically under
# this project's CPack staging directory.
$prefix = $stagingDirectory.TrimEnd([IO.Path]::DirectorySeparatorChar) + [IO.Path]::DirectorySeparatorChar
$stagingProcesses = Get-CimInstance Win32_Process | Where-Object {
    $_.ExecutablePath -and
    $_.ExecutablePath.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)
}

foreach ($process in $stagingProcesses) {
    Write-Host (
        "[INFO] Stopping process using CPack staging: {0} (PID {1})" -f
        $process.Name,
        $process.ProcessId
    )
    Stop-Process -Id $process.ProcessId -Force -ErrorAction SilentlyContinue
}

# Antivirus/indexers may hold a just-created file briefly. Retry cleanup for a
# few seconds instead of letting CPack fail immediately with the vague
# "Problem removing toplevel directory" message.
$maxAttempts = 10
for ($attempt = 1; $attempt -le $maxAttempts; $attempt++) {
    try {
        if (Test-Path -LiteralPath $stagingDirectory) {
            Remove-Item -LiteralPath $stagingDirectory -Recurse -Force -ErrorAction Stop
        }

        if (-not (Test-Path -LiteralPath $stagingDirectory)) {
            Write-Host "[INFO] Previous CPack staging directory removed."
            exit 0
        }
    }
    catch {
        Write-Warning (
            "Cleanup attempt {0}/{1} failed: {2}" -f
            $attempt,
            $maxAttempts,
            $_.Exception.Message
        )
    }

    Start-Sleep -Milliseconds 500
}

throw "Unable to remove CPack staging directory after $maxAttempts attempts: $stagingDirectory"
