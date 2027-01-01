# Run from a clean Windows x64 checkout with PowerShell 7.
# Requires a release build of Qillqay.exe from compilar.cmd.
[CmdletBinding()]
param([string]$MakeNSIS)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'Qillqay.exe'
$setup = Join-Path $root 'Instalar Qillqay.exe'
$version = (Get-Item -LiteralPath $project).VersionInfo.ProductVersion
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw 'Invalid product version' }
if ($env:GITHUB_REF_TYPE -eq 'tag' -and $env:GITHUB_REF_NAME -cne "v$version") {
    throw "Expected tag v$version"
}

function Get-BuildCompiler {
    # Both sources must deliver the exact NSIS 3.13 archive.
    $expected = 'BA63DFFC4410EE89193E1CB5A41989991BD77C61068DA17E3156D136B7B0B3D8'
    $urls = @(
        'https://downloads.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip'
        'https://github.com/egoist/mygo/releases/download/nsis-3.13/nsis-3.13.zip'
    )
    $archive = Join-Path $work 'nsis.zip'
    foreach ($url in $urls) {
        try {
            Invoke-WebRequest -Uri $url -OutFile $archive -TimeoutSec 60
            if ((Get-FileHash -Algorithm SHA256 -LiteralPath $archive).Hash -eq $expected) {
                Expand-Archive -LiteralPath $archive -DestinationPath $work
                return Join-Path $work 'nsis-3.13\makensis.exe'
            }
            Write-Warning "Rejected unexpected SHA-256 from $url"
        } catch { Write-Warning $_.Exception.Message }
    }
    throw 'Cannot obtain a verified NSIS 3.13 compiler'
}

$work = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ("qillqay-nsis-" + [guid]::NewGuid().ToString('N')))
try {
    if (!$MakeNSIS) { $MakeNSIS = Get-BuildCompiler }
    $compiler = (Get-Item -LiteralPath $MakeNSIS).FullName
    & (Join-Path $PSScriptRoot 'empaquetar.ps1') -MakeNSIS $compiler
    foreach ($path in @($project, $setup)) {
        $info = (Get-Item -LiteralPath $path).VersionInfo
        if ($info.ProductName -cne 'Qillqay' -or $info.ProductVersion -cne $version -or
            $info.FileVersion -cne $version -or $info.OriginalFilename -cne $info.FileName.Split('\')[-1]) {
            throw "Unexpected file metadata in $path"
        }
    }
    $out = Join-Path $root 'dist'
    New-Item -ItemType Directory -Path $out -Force | Out-Null
    $package = Join-Path $out "Qillqay-$version-windows-x64.zip"
    Compress-Archive -LiteralPath $setup -DestinationPath $package -CompressionLevel Optimal -Force
    $verify = Join-Path $work 'check'
    Expand-Archive -LiteralPath $package -DestinationPath $verify
    $payload = @(Get-ChildItem -LiteralPath $verify -Force)
    if ($payload.Count -ne 1 -or $payload[0].Name -cne 'Instalar Qillqay.exe' -or
        (Get-FileHash -LiteralPath $payload[0].FullName).Hash -ne (Get-FileHash -LiteralPath $setup).Hash) {
        throw 'Unexpected ZIP contents'
    }
    $lines = foreach ($path in @($package, $setup, $project)) {
        $hash = (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash.ToLowerInvariant()
        "$hash  $([IO.Path]::GetFileName($path))"
    }
    $lines | Set-Content -LiteralPath (Join-Path $out 'SHA256SUMS.txt') -Encoding ascii
    $lines
} finally {
    if ($work.Parent.FullName -eq [IO.Path]::GetTempPath().TrimEnd('\') -and $work.Name -match '^qillqay-nsis-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $work.FullName -Recurse -Force
    }
}

# Exercise the actual release on the WinGet test branch during a manual Windows run.
if ($env:GITHUB_EVENT_NAME -eq 'workflow_dispatch' -and $env:GITHUB_REF_NAME -eq 'test/winget-package-0.28.17' -and $env:RUNNER_ENVIRONMENT -eq 'github-hosted') {
    & (Join-Path $PSScriptRoot 'probar-winget.ps1')
}
