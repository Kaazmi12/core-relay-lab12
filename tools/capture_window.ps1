# Usage: capture_window.ps1 -Process core_relay -Name game -Delay 3
param([string]$Process = "Code", [string]$Name = "window", [int]$Delay = 2)
. "$PSScriptRoot\window_capture.ps1"
Start-Sleep -Seconds $Delay
Save-WindowShot $Process $Name
