# Rebuild the saved daytime lighting rig on /Game/Maps/L_CityBlock_MVP.
# Runs the editor headless and executes Scripts\setup_lighting.py, which spawns
# SUN_Sun / SUN_Fill / SKY_Light / SKY_Atmosphere / FOG_Haze / SUN_PostProcess /
# EDITOR_Ground, saves the map, and logs the saved values.
#
# IMPORTANT: close the Unreal Editor first. It keeps the map loaded, so the
# headless save fails while it is open.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File setup_lighting.ps1
#   $env:DW_EXPOSURE = 'none'   # leave engine auto exposure alone
#   $env:DW_EV = '1.0'          # fixed EV100 for Auto Exposure Basic

$project = Join-Path $PSScriptRoot '..\DrugWarsCity.uproject' | Resolve-Path
$script = Join-Path $PSScriptRoot 'setup_lighting.py'
$editorCmd = 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$log = Join-Path $PSScriptRoot '..\Saved\Logs\DrugWarsCity.log'

if (Get-Process UnrealEditor -ErrorAction SilentlyContinue) {
	Write-Host "The Unreal Editor is open and holds the map. Close it, then re-run this script."
	exit 1
}

$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'
${env:UE-LocalDataCachePath} = 'F:\UnrealDDC'

& $editorCmd "`"$project`"" "-ExecutePythonScript=$script" -unattended -nosplash -nullrhi -stdout | Out-Null

if (Test-Path $log) {
	Select-String -Path $log -Pattern 'DW lights' | Select-Object -Last 12 | ForEach-Object { $_.Line }
}
