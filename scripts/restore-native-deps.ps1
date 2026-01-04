[CmdletBinding()]
param(
  [string]$NuGetVersion = 'latest',
  [string]$PackagesDirectory = (Join-Path $PSScriptRoot '..\\WTLHelper\\packages')
)

$ErrorActionPreference = 'Stop'

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$toolsDir = Join-Path $repoRoot 'tools\\nuget'
$nugetExe = Join-Path $toolsDir 'nuget.exe'

if (-not (Test-Path -LiteralPath $toolsDir)) {
  New-Item -ItemType Directory -Path $toolsDir | Out-Null
}

if (-not (Test-Path -LiteralPath $nugetExe)) {
  $url = if ($NuGetVersion -eq 'latest') {
    'https://dist.nuget.org/win-x86-commandline/latest/nuget.exe'
  } else {
    \"https://dist.nuget.org/win-x86-commandline/v$NuGetVersion/nuget.exe\"
  }

  Write-Host \"Downloading nuget.exe ($NuGetVersion) to $nugetExe\"
  Invoke-WebRequest -Uri $url -OutFile $nugetExe
}

Write-Host 'NuGet:'
& $nugetExe | Select-Object -First 2

$packagesConfigFiles = @(
  (Join-Path $repoRoot 'WTLHelper\\packages.config'),
  (Join-Path $repoRoot 'WTLHelper\\BasicDemo\\packages.config'),
  (Join-Path $repoRoot 'WTLHelper\\HexTest\\packages.config')
) | Where-Object { Test-Path -LiteralPath $_ }

if ($packagesConfigFiles.Count -eq 0) {
  throw 'No packages.config files found under WTLHelper/'
}

foreach ($cfg in $packagesConfigFiles) {
  Write-Host \"Restoring: $cfg\"
  & $nugetExe restore $cfg -PackagesDirectory $PackagesDirectory -NonInteractive
}

$expected = @(
  (Join-Path $PackagesDirectory 'wtl.10.0.10320\\build\\native\\wtl.targets'),
  (Join-Path $PackagesDirectory 'Microsoft.Windows.ImplementationLibrary.1.0.220914.1\\build\\native\\Microsoft.Windows.ImplementationLibrary.targets'),
  (Join-Path $PackagesDirectory 'Detours.4.0.1\\build\\native\\Detours.targets')
)

foreach ($p in $expected) {
  if (-not (Test-Path -LiteralPath $p)) {
    throw \"Restore completed, but expected file is missing: $p\"
  }
}

Write-Host \"OK: restored native deps to $PackagesDirectory\"

