# Run only from the packaging tests on a disposable hosted Windows runner.
$ErrorActionPreference='Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted' -or $env:GITHUB_REF_NAME -ne 'test/winget-package-0.28.17') { throw 'Isolated CI only' }
powershell.exe -NoProfile -NonInteractive -File "$PSScriptRoot\preparar-winget.ps1"
if ($LASTEXITCODE) { throw 'WinGet unavailable' }
$env:WINGET_EXE = (Get-Content -LiteralPath "$env:RUNNER_TEMP\winget-exe.txt" -Raw).Trim()
$ErrorActionPreference = 'Stop'
if ($env:RUNNER_ENVIRONMENT -ne 'github-hosted') { throw 'Use a disposable hosted runner' }
$manifest = (Resolve-Path 'manifests/q/Qillqay/Qillqay/0.28.17').Path
$arp = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Qillqay'
$app = Join-Path $env:ProgramFiles 'Qillqay\Qillqay.exe'
$welcome = 'HKLM:\SOFTWARE\Qillqay'
function Invoke-PackageTest {
  $command = @($args) + '--disable-interactivity'
  Write-Host "Testing: winget $command"
  $process = Start-Process -FilePath $env:WINGET_EXE -ArgumentList $command -NoNewWindow -PassThru
  for ($i = 0; $i -lt 6; $i++) {
    if ($process.WaitForExit(15000)) {
      if ($process.ExitCode -ne 0) { throw "WinGet $args failed ($($process.ExitCode))" }
      return
    }
    Write-Host "Still running. App installed: $(Test-Path $app), uninstall entry: $(Test-Path $arp)"
    Get-CimInstance Win32_Process | Where-Object { $_.Name -match 'winget|qillqay|Desinstalar|setup|smartscreen|consent|explorer' -or $_.ParentProcessId -eq $process.Id } |
      Select-Object Name,ProcessId,ParentProcessId,@{Name='PackageArgs';Expression={ if($_.Name -match 'qillqay|Desinstalar'){$_.CommandLine} }} |
      Format-List | Out-Host
  }
  throw "WinGet $args timed out"
}
function Confirm-Installed([string]$version) {
  $entry = Get-ItemProperty -LiteralPath $arp
  if ($entry.DisplayName -ne 'Qillqay' -or $entry.Publisher -ne 'Qillqay' -or
      $entry.DisplayVersion -ne $version -or $entry.QuietUninstallString -notmatch 'Desinstalar.exe" /S$' -or
      (Get-Item -LiteralPath $app).VersionInfo.ProductVersion -ne $version) {
    throw "Unexpected executable or uninstall metadata for $version"
  }
  Write-Host "Verified Qillqay $version executable and uninstall entry."
}
function Confirm-Removed {
  for ($i = 0; $i -lt 30; $i++) {
    if (!(Test-Path $arp) -and !(Test-Path $app)) { return }
    Start-Sleep -Seconds 1
  }
  throw 'Qillqay is still installed'
}
if ((Test-Path $arp) -or (Test-Path $app)) { throw 'Expected a clean VM' }
Invoke-PackageTest validate --manifest $manifest
Invoke-PackageTest settings --enable LocalManifestFiles
try {
  Invoke-PackageTest install --manifest $manifest --silent --scope machine
  Confirm-Installed '0.28.17'
  Invoke-PackageTest uninstall --manifest $manifest --silent
  Confirm-Removed
  $old = Join-Path $env:RUNNER_TEMP 'Qillqay-0.28.16-Setup-x64.exe'
  Invoke-WebRequest -Uri 'https://github.com/Techpriest776/Qillqay/releases/download/v0.28.16/Qillqay-0.28.16-Setup-x64.exe' -OutFile $old
  if ((Get-FileHash $old).Hash -ne '34ccbbe4c97159f41424573eaf2e904d9c276e77ae6ec125adb2653b1af1f19e') { throw 'Unexpected 0.28.16 digest' }
  $setup = Start-Process -FilePath $old -ArgumentList '/S','/NODESKTOP' -WindowStyle Hidden -Wait -PassThru
  if ($setup.ExitCode) { throw "0.28.16 setup failed ($($setup.ExitCode))" }
  Confirm-Installed '0.28.16'
  $marker = (Get-ItemProperty $welcome).WelcomeId
  Invoke-PackageTest upgrade --manifest $manifest --silent --scope machine
  Confirm-Installed '0.28.17'
  if (!$marker -or (Get-ItemProperty $welcome).WelcomeId -ne $marker) { throw 'First-run marker changed' }
  Invoke-PackageTest uninstall --manifest $manifest --silent
  Confirm-Removed
  Write-Host 'Clean install, removal, in-place upgrade and final removal passed.'
} finally {
  Invoke-PackageTest settings --disable LocalManifestFiles
}
