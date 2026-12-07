$ErrorActionPreference = 'Stop'
$installer = Join-Path $PSScriptRoot '../scripts/install-windows.ps1'
$tokens = $null
$errors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($installer, [ref]$tokens, [ref]$errors)
if ($errors.Count) { throw ($errors | Out-String) }
# Load the pure command builder without running system setup or editing RunOnce.
$function = $ast.Find({ param($node)
    $node -is [System.Management.Automation.Language.FunctionDefinitionAst] -and $node.Name -eq 'Get-ResumeCommand'
}, $true)
if (!$function) { throw 'Resume command builder not found.' }
Invoke-Expression $function.Extent.Text

$selected = Get-ResumeCommand -InstallerPath 'C:\Users\Player Space\install-windows.ps1' -Options @{
    Distro = 'Ubuntu-Custom'; SourceRef = 'installer-check-test'
    SourceDirectory = '/home/player/source with spaces'; UserName = 'player'; NoLaunch = $true
}
foreach ($expected in @('-File "C:\Users\Player Space\install-windows.ps1"', '-Distro "Ubuntu-Custom"',
    '-SourceRef "installer-check-test"', '-SourceDirectory "/home/player/source with spaces"',
    '-UserName "player"', '-NoLaunch')) {
    if (!$selected.Contains($expected)) { throw "Resume lost option: $expected" }
}
if ($selected.Contains('-BootstrapWsl')) { throw 'Resume must run full setup after WSL bootstrap.' }
$default = Get-ResumeCommand -InstallerPath 'C:\installer.ps1' -Options @{
    Distro = 'Ubuntu-24.04'; SourceRef = 'main'; NoLaunch = $false
}
if ($default.Contains('-NoLaunch') -or $default.Contains('-SourceDirectory') -or $default.Contains('-UserName')) {
    throw 'Absent options must stay absent on resume.'
}
$trailing = Get-ResumeCommand -InstallerPath 'C:\installer.ps1' -Options @{ SourceDirectory = '/home/player/space path\' }
if (!$trailing.Contains('-SourceDirectory "/home/player/space path\\"')) { throw 'Trailing slash was not quoted safely.' }
Write-Output 'PASS: installer syntax and reboot resume preserve the installation options.'
