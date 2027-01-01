$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Use a disposable hosted runner' }
$installed = Get-AppxPackage -Name Microsoft.DesktopAppInstaller
if (-not $installed -or ([version]$installed.Version -lt [version]'1.28.0.0')) {
  $base = 'https://github.com/microsoft/winget-cli/releases/download/v1.30.320'
  $files = @{
    'DesktopAppInstaller_Dependencies.zip' = '30201a7a84d2204ec2f22729794f86f726cde5c6f33437d1e54a2bc113b500a0'
    'Microsoft.DesktopAppInstaller_8wekyb3d8bbwe.msixbundle' = 'b2e5161a4e767b18965712a709ddb1b9c01e277a315deb0e125637fa2e627a3c'
  }
  Push-Location $env:RUNNER_TEMP
  foreach ($name in $files.Keys) {
    Invoke-WebRequest -UseBasicParsing -Uri "$base/$name" -OutFile $name
    if ((Get-FileHash $name).Hash -ne $files[$name]) { throw "Unexpected digest for $name" }
  }
  Expand-Archive DesktopAppInstaller_Dependencies.zip -DestinationPath deps
  $deps = @(Get-ChildItem .\deps -File -Recurse | Where-Object { $_.FullName -match 'x64' -and $_.Extension -in '.appx','.msix' })
  if (-not $deps.Count) { throw 'No x64 dependencies found' }
  Add-AppxPackage -Path .\Microsoft.DesktopAppInstaller_8wekyb3d8bbwe.msixbundle -DependencyPath $deps.FullName
  Pop-Location
  $installed = Get-AppxPackage -Name Microsoft.DesktopAppInstaller
}
$exe = Join-Path $installed.InstallLocation 'winget.exe'
if (!(Test-Path $exe)) { throw 'WinGet executable unavailable' }
Set-Content -Encoding Unicode -Path "$env:RUNNER_TEMP\winget-exe.txt" -Value $exe
& $exe --version
if ($LASTEXITCODE) { throw 'Could not start WinGet' }
