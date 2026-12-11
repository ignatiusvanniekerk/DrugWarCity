# Automated smoke test: boots the game, exercises HUD/trade/day/event code paths,
# takes two screenshots, and quits. Check Saved/Logs/DrugWarsCity.log for [DW] lines.
# Screenshots land in Saved/Screenshots/Windows/.

$project = Join-Path $PSScriptRoot '..\DrugWarsCity.uproject' | Resolve-Path
$editor = 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'

$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'
${env:UE-LocalDataCachePath} = 'F:\UnrealDDC'

New-Item -ItemType Directory -Force 'F:\UnrealDDC' | Out-Null

& $editor $project -game -windowed -resx=1280 -resy=720 -nosplash -log `
  -DDC-ForceMemoryCache -DWSmokeTest
