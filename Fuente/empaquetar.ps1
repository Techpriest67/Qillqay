param([string]$MakeNSIS)
$ErrorActionPreference='Stop'
if (!$MakeNSIS) {
    $cmd = Get-Command makensis.exe -ErrorAction SilentlyContinue
    if ($cmd) { $MakeNSIS=$cmd.Source }
    else {
        $MakeNSIS = Get-Item -Path 'C:\Program Files (x86)\NSIS\makensis.exe','C:\Program Files\NSIS\makensis.exe' -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty FullName
    }
}
if (!$MakeNSIS) {throw 'Instala NSIS 3 o indica una ruta con -MakeNSIS.'}
Push-Location $PSScriptRoot
try {
    if (!(Test-Path -LiteralPath '..\Qillqay.exe')) { throw 'Compila primero con compilar.cmd validar.' }
    & $MakeNSIS /V3 instalador.nsi
    if ($LASTEXITCODE -ne 0) {throw "NSIS $LASTEXITCODE"}
    Get-FileHash -LiteralPath '..\Qillqay.exe','..\Instalar Qillqay.exe'
} finally { Pop-Location }
