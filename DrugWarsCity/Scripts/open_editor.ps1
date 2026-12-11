# Open the DrugWarsCity project in the Unreal Editor (not game mode).
# The editor loads /Game/Maps/L_CityBlock_MVP from Config\DefaultEngine.ini,
# with the landmark buildings (BLD_*) and placeholder NPCs (NPC_*) already placed.
#
# Usage:
#   powershell -ExecutionPolicy Bypass -File open_editor.ps1
#   powershell -ExecutionPolicy Bypass -File open_editor.ps1 -Map /Game/Maps/Other

param(
	[string]$Map = ""
)

$project = Join-Path $PSScriptRoot '..\DrugWarsCity.uproject' | Resolve-Path
$editor = 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'

$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'
${env:UE-LocalDataCachePath} = 'F:\UnrealDDC'

New-Item -ItemType Directory -Force 'F:\UnrealDDC' | Out-Null

$cliArgs = @("`"$project`"", '-DDC-ForceMemoryCache')
if ($Map) { $cliArgs += "`"$Map`"" }

Start-Process -FilePath $editor -ArgumentList $cliArgs | Out-Null
Write-Host "Unreal Editor starting. The level with the buildings and NPCs will load automatically."
Write-Host "Press Play inside the editor to run the game."
