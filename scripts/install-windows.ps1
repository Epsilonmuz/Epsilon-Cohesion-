# Installs Epsilon Cohesion VST3 into the standard system VST3 folder.
$ErrorActionPreference = "Stop"
if (-not ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell "-ExecutionPolicy Bypass -File `"$PSCommandPath`"" -Verb RunAs; exit
}
$src = Join-Path $PSScriptRoot "Epsilon Cohesion.vst3"
$dst = Join-Path $env:CommonProgramFiles "VST3"
New-Item -ItemType Directory -Force -Path $dst | Out-Null
Copy-Item -Recurse -Force $src $dst
Write-Host "Installed to $dst\Epsilon Cohesion.vst3"
Read-Host "Press Enter to close"
