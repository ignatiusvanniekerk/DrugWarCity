# Build the DrugWarsCity editor target.
# UE 5.8's editor modules look for a .NET Framework SDK; UE_SDKS_ROOT points at a
# local AutoSDK stub so the build works with VS Build Tools alone.

$project = Join-Path $PSScriptRoot '..\DrugWarsCity.uproject' | Resolve-Path
$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'

& 'E:\epic\UE_5.8\Engine\Build\BatchFiles\Build.bat' DrugWarsCityEditor Win64 Development `
  -Project="$project" -WaitMutex
