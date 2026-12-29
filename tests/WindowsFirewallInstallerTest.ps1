# Read-only verification of installer-managed Windows Firewall rules.
# Run in an elevated PowerShell on a Windows test machine, after install/upgrade
# or uninstall. This script never creates, changes or deletes rules.
param(
    [Parameter(Mandatory)]
    [ValidateSet('Full', 'Lite')]
    [string]$Edition,
    [Parameter(Mandatory)]
    [ValidateSet('Private', 'Public', 'PrivatePublic', 'None')]
    [string]$Profiles,
    [string]$InstallDir
)
$ErrorActionPreference = 'Stop'
$product = if ($Edition -eq 'Full') { 'FluorCalibTool' } else { 'FluorCalibToolLite' }
$profileMask = @{ Private = 2; Public = 4; PrivatePublic = 6; None = 0 }[$Profiles]
if ($profileMask -ne 0) {
    if ([string]::IsNullOrWhiteSpace($InstallDir)) { throw 'Specify the actual installation directory.' }
    $exe = [IO.Path]::GetFullPath((Join-Path $InstallDir "bin\$product.exe"))
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw "Executable not found: $exe" }
}
$policy = New-Object -ComObject HNetCfg.FwPolicy2
$rules = $policy.Rules
$expectations = @(
    @{ Name = "$product.Installer.TCP.10087"; Protocol = 6; Port = '10087' },
    @{ Name = "$product.Installer.UDP.10089"; Protocol = 17; Port = '10089' }
)
foreach ($expected in $expectations) {
    $found = @($rules | Where-Object { $_.Name -ceq $expected.Name })
    if ($profileMask -eq 0) {
        if ($found.Count -ne 0) { throw "Unexpected remaining rule: $($expected.Name)" }
        Write-Host "PASS: absent $($expected.Name)"
        continue
    }
    if ($found.Count -ne 1) { throw "Expected exactly one $($expected.Name), got $($found.Count)" }
    $rule = $found[0]
    if ($rule.ApplicationName -ine $exe -or
        [int]$rule.Protocol -ne $expected.Protocol -or
        $rule.LocalPorts -ne $expected.Port -or
        $rule.RemoteAddresses -ine 'LocalSubnet' -or
        [int]$rule.Profiles -ne $profileMask -or
        [int]$rule.Direction -ne 1 -or [int]$rule.Action -ne 1 -or
        -not $rule.Enabled -or $rule.EdgeTraversal) {
        throw "Unexpected rule settings: $($expected.Name)"
    }
    Write-Host "PASS: $($expected.Name) $Profiles $exe"
}
if ($profileMask -ne 0 -and [int]$policy.LocalPolicyModifyState -ne 0) {
    Write-Warning 'Local policy may not be effective for the current network profile. Verify domain policy and actual instrument connectivity.'
}
