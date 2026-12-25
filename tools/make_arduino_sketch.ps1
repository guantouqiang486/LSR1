param(
    [string]$OutDir = (Join-Path $PSScriptRoot "..\arduino\LSR1")
)

$ErrorActionPreference = "Stop"
$root = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$out = [System.IO.Path]::GetFullPath($OutDir)

New-Item -ItemType Directory -Force -Path $out | Out-Null
Copy-Item (Join-Path $root "src\config.h") (Join-Path $out "config.h") -Force
Copy-Item (Join-Path $root "src\distance_tracker.h") (Join-Path $out "distance_tracker.h") -Force
Copy-Item (Join-Path $root "src\distance_tracker.cpp") (Join-Path $out "distance_tracker.cpp") -Force
Copy-Item (Join-Path $root "src\main.cpp") (Join-Path $out "LSR1.ino") -Force

Write-Host "Arduino sketch created:"
Write-Host "  $out\LSR1.ino"
Write-Host "  $out\config.h"
Write-Host "  $out\distance_tracker.h"
Write-Host "  $out\distance_tracker.cpp"
Write-Host ""
Write-Host "Open LSR1.ino in Arduino IDE, install 'VL53L8CX' by STMicroelectronics,"
Write-Host "'Adafruit GFX Library' and 'Adafruit ST7735 and ST7789 Library',"
Write-Host "then edit config.h before uploading."
