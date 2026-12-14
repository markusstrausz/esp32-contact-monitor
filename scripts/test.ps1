param(
  [switch]$SkipFirmware
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Push-Location $Root

try {
  Write-Host "=== 1/3 Host C++ Unit Tests ==="
  $Gpp = (Get-Command g++ -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)
  if (-not $Gpp -and (Test-Path "C:\msys64\ucrt64\bin\g++.exe")) {
    $env:PATH = "C:\msys64\ucrt64\bin;$env:PATH"
    $Gpp = "C:\msys64\ucrt64\bin\g++.exe"
  }
  if (-not $Gpp) { throw "g++ nicht gefunden (PATH oder C:\msys64\ucrt64\bin)." }

  $JsonInc = ".pio\libdeps\esp32s3_n16r8\ArduinoJson\src"
  if (-not (Test-Path $JsonInc)) { $JsonInc = ".pio\libdeps\esp32c3_supermini\ArduinoJson\src" }
  if (-not (Test-Path $JsonInc)) { throw "ArduinoJson nicht unter .pio\libdeps gefunden (zuerst PlatformIO bauen)." }

  $Exe = Join-Path $env:TEMP "esp32_contact_monitor_host_tests.exe"
  & $Gpp -std=c++17 -O2 -Wall -Wextra -Werror -static `
    -Itest\host\stubs "-I$JsonInc" -Isrc `
    test\host\test_config_trigger.cpp src\ConfigValidation.cpp src\Trigger.cpp `
    -o $Exe
  if ($LASTEXITCODE -ne 0) { throw "Host-Test-Kompilierung fehlgeschlagen." }
  & $Exe
  if ($LASTEXITCODE -ne 0) { throw "Host-Unit-Tests fehlgeschlagen." }

  Write-Host "=== 2/3 Web UI & JS Tests ==="
  node test\host\test_web_requests.js
  if ($LASTEXITCODE -ne 0) { throw "Web-UI-Tests fehlgeschlagen." }

  if (-not $SkipFirmware) {
    Write-Host "=== 3/3 PlatformIO Firmware Builds ==="
    $Pio = (Get-Command pio -ErrorAction SilentlyContinue | Select-Object -First 1 -ExpandProperty Source)
    if (-not $Pio -and (Test-Path "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe")) {
      $Pio = "$env:USERPROFILE\.platformio\penv\Scripts\pio.exe"
    }
    if (-not $Pio) { throw "PlatformIO CLI (pio) nicht gefunden." }

    & $Pio run -e esp32c3_supermini
    if ($LASTEXITCODE -ne 0) { throw "Build fuer esp32c3_supermini fehlgeschlagen." }
    & $Pio run -e esp32s3_n16r8
    if ($LASTEXITCODE -ne 0) { throw "Build fuer esp32s3_n16r8 fehlgeschlagen." }
  }

  Write-Host "ALL TESTS PASSED"
} finally {
  Pop-Location
}
