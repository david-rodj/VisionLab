<#
    make_dist.ps1 — genera el despliegue portable de VisionLab.

    Uso:
        .\tools\make_dist.ps1
        .\tools\make_dist.ps1 -Config Debug
        .\tools\make_dist.ps1 -BuildDir build\msbuild\Release

    Copia el ejecutable, las DLL de Qt/OpenCV, los plugins de Qt, las
    muestras y la documentación en dist\VisionLab. Devuelve código de
    salida distinto de 0 si falta cualquier pieza obligatoria.
#>
[CmdletBinding()]
param(
    [string]$Config = 'Release',
    [string]$BuildDir = '',
    [string]$OutDir = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $BuildDir) {
    $BuildDir = Join-Path $root "build\vs2026-x64\$Config"
}
if (-not [System.IO.Path]::IsPathRooted($BuildDir)) {
    $BuildDir = Join-Path $root $BuildDir
}
if (-not $OutDir) {
    $OutDir = Join-Path $root 'dist\VisionLab'
}
if (-not [System.IO.Path]::IsPathRooted($OutDir)) {
    $OutDir = Join-Path $root $OutDir
}

Write-Host "Origen : $BuildDir"
Write-Host "Destino: $OutDir"

if (-not (Test-Path $BuildDir)) {
    Write-Error "No existe el directorio de compilación: $BuildDir"
    exit 2
}

$exe = Join-Path $BuildDir 'VisionLab.exe'
if (-not (Test-Path $exe)) {
    Write-Error "No se encontró VisionLab.exe en $BuildDir. Compila antes de generar dist."
    exit 2
}

if (Test-Path $OutDir) {
    Remove-Item $OutDir -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null

# 1. Ejecutable y DLLs (Qt + OpenCV) y plugins de Qt.
Copy-Item (Join-Path $BuildDir '*') $OutDir -Recurse -Force

# Las bibliotecas estáticas de compilación no forman parte de la entrega.
Get-ChildItem $OutDir -Filter '*.lib' -File -ErrorAction SilentlyContinue | Remove-Item -Force
Get-ChildItem $OutDir -Filter '*.pdb' -File -Recurse -ErrorAction SilentlyContinue | Remove-Item -Force

# 2. Muestras y documentación.
foreach ($folder in @('samples', 'docs')) {
    $src = Join-Path $root $folder
    if (Test-Path $src) {
        Copy-Item $src (Join-Path $OutDir $folder) -Recurse -Force
    }
}
Copy-Item (Join-Path $root 'README.md') (Join-Path $OutDir 'README.md') -Force

# 3. Verificación mínima del paquete.
$required = @(
    'VisionLab.exe',
    'Qt6Core.dll',
    'Qt6Gui.dll',
    'Qt6Widgets.dll',
    'opencv_world500.dll',
    (Join-Path 'platforms' 'qwindows.dll')
)
$missing = @()
foreach ($item in $required) {
    if (-not (Test-Path (Join-Path $OutDir $item))) {
        $missing += $item
    }
}
if ($missing.Count -gt 0) {
    Write-Host "Faltan en el paquete:" -ForegroundColor Red
    $missing | ForEach-Object { Write-Host "  - $_" -ForegroundColor Red }
    exit 1
}

$size = (Get-ChildItem $OutDir -Recurse -File | Measure-Object -Property Length -Sum).Sum
Write-Host ("Paquete generado en {0} ({1:N1} MB)" -f $OutDir, ($size / 1MB)) -ForegroundColor Green
exit 0
