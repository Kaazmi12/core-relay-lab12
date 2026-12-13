# Builds Core Relay, runs every lab check in the VS Code terminal one at a time, and saves a
# screenshot of the VS Code window after each one (screenshots\NN_name.png). Then it opens the
# game in its two demo states and saves those windows too.
$ErrorActionPreference = "Continue"
Remove-Item -Recurse -Force (Join-Path (Split-Path $PSScriptRoot -Parent) "screenshots") -ErrorAction SilentlyContinue
$root = Split-Path $PSScriptRoot -Parent
Set-Location $root
$env:PATH = "C:\raylib\w64devkit\bin;" + $env:PATH
. "$PSScriptRoot\window_capture.ps1"

function Step([string]$Name, [scriptblock]$Body) {
    Clear-Host
    & $Body
    Start-Sleep -Milliseconds 1500
    Save-WindowShot "Code" $Name "*CoreRelay*"
}

# close any copy of the game that is still running, so its .exe can be rebuilt
Get-Process core_relay, raylib_warmup -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Milliseconds 500
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release -DRELAY_RAYLIB_SOURCE_DIR=../raylib-5.5 | Out-Null
Step "01_build" { cmd /c "cmake --build build -j 4 2>&1" | Select-Object -Last 25 }
$c = ".\build\core_relay_console.exe"
Step "02_task1_bfs"            { & $c --compact 1 }
Step "03_task2_3_queues_ticks" { & $c --compact 3 }
Step "04_task4_success"        { & $c --compact 4a }
Step "05_task4_broken"         { & $c --compact 4b }
Step "06_task4_repaired"       { & $c --compact 4r }
Step "07_task4_check1_noscout" { & $c --compact 4c1 }
Step "08_task4_check2_latescout" { & $c --compact 4c2 }
Step "09_task4_check3_4"       { & $c --compact 4c3; & $c --compact 4c4 }
Step "10_task5_maze"           { & $c --compact 5 42 }
Step "11_task6_generation"     { & $c --compact 6a 42 }
Step "12_task6_replay"         { & $c --compact 6b 42 }

foreach ($demo in @(@("blocked", "13_game_blocked_move"), @("win", "14_game_generated_win"))) {
    $p = Start-Process ".\build\core_relay.exe" -ArgumentList "--demo", $demo[0] -PassThru -WindowStyle Normal
    Start-Sleep -Seconds 3
    Save-WindowShot "core_relay" $demo[1] "Core Relay"
    Stop-Process -Id $p.Id -ErrorAction SilentlyContinue
}
Clear-Host
Write-Host "All checks done. Screenshots are in the screenshots folder."
Get-ChildItem screenshots -Filter *.png | ForEach-Object { Write-Host "  $($_.Name)" }
