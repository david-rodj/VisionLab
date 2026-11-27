<#
    capture_gui.ps1 — genera una captura PNG de la ventana de VisionLab.

    Uso:
        .\tools\capture_gui.ps1 -Output docs\captura_filtros.png
        .\tools\capture_gui.ps1 -Image samples\monedas.png -Tab 1 -Op 1 -Output docs\captura_filtros.png

    Abre la aplicación con una imagen y una operación, espera a que se
    pinte la ventana y guarda la captura en la ruta indicada.
#>
[CmdletBinding()]
param(
    [string]$Exe = '',
    [string]$Image = 'samples\monedas.png',
    [int]$Tab = 1,
    [int]$Op = 1,
    [string]$Output = 'docs\captura_filtros.png',
    [int]$DelaySeconds = 4
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $Exe) {
    $Exe = Join-Path $root 'build\vs2026-x64\Release\VisionLab.exe'
}
function Resolve-ProjectPath([string]$path) {
    if ([System.IO.Path]::IsPathRooted($path)) { return $path }
    return (Join-Path $root $path)
}

$Exe = Resolve-ProjectPath $Exe
$Image = Resolve-ProjectPath $Image
$Output = Resolve-ProjectPath $Output

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public static class VisionLabWin32 {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr hWnd, int nCmdShow);
}
"@

if (-not (Test-Path $Exe)) { Write-Error "No existe el ejecutable: $Exe"; exit 2 }

$args = @()
if ($Image -and (Test-Path $Image)) { $args += @('--open', $Image) }
$args += @('--apply', "$Tab", "$Op")

$proc = Start-Process -FilePath $Exe -ArgumentList $args -PassThru
try {
    $handle = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $handle -eq [IntPtr]::Zero; $i++) {
        Start-Sleep -Milliseconds 250
        $proc.Refresh()
        $handle = $proc.MainWindowHandle
    }
    if ($handle -eq [IntPtr]::Zero) { Write-Error 'No se encontró la ventana principal.'; exit 3 }

    [VisionLabWin32]::ShowWindow($handle, 9) | Out-Null   # SW_RESTORE
    [VisionLabWin32]::SetForegroundWindow($handle) | Out-Null
    Start-Sleep -Seconds $DelaySeconds

    $rect = New-Object VisionLabWin32+RECT
    if (-not [VisionLabWin32]::GetWindowRect($handle, [ref]$rect)) {
        Write-Error 'No se pudo leer el rectángulo de la ventana.'
        exit 3
    }
    $w = $rect.Right - $rect.Left
    $h = $rect.Bottom - $rect.Top
    $bmp = New-Object System.Drawing.Bitmap $w, $h
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.CopyFromScreen($rect.Left, $rect.Top, 0, 0, (New-Object System.Drawing.Size $w, $h))
    $g.Dispose()

    $outDir = Split-Path -Parent $Output
    if ($outDir -and -not (Test-Path $outDir)) { New-Item -ItemType Directory -Force -Path $outDir | Out-Null }
    $bmp.Save($Output, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
    Write-Host "Captura guardada: $Output ($w x $h)" -ForegroundColor Green
}
finally {
    if ($proc -and -not $proc.HasExited) { $proc.CloseMainWindow() | Out-Null; Start-Sleep -Milliseconds 500 }
    if ($proc -and -not $proc.HasExited) { $proc.Kill() | Out-Null }
}
exit 0
