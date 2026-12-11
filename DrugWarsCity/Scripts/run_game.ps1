# Launch Drug Wars: City Walk in standalone game mode.
# Keeps Unreal's derived data cache and SDK lookups off the small C: drive.
# Also focuses the game window once it appears so keyboard/mouse input is captured.

param(
	[int]$ResX = 1600,
	[int]$ResY = 900
)

$project = Join-Path $PSScriptRoot '..\DrugWarsCity.uproject' | Resolve-Path
$editor = 'E:\epic\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe'

$env:UE_SDKS_ROOT = 'F:\UE_AutoSDK'
${env:UE-LocalDataCachePath} = 'F:\UnrealDDC'

New-Item -ItemType Directory -Force 'F:\UnrealDDC' | Out-Null

Add-Type @'
using System;
using System.Runtime.InteropServices;
public class DWFocus {
	[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
	[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int cmd);
	[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
	[DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, IntPtr pid);
	[DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool f);
	[DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
}
'@

$proc = Start-Process -FilePath $editor -PassThru -ArgumentList @(
	"`"$project`"", '-game', '-windowed', "-resx=$ResX", "-resy=$ResY", '-log', '-DDC-ForceMemoryCache'
)

# Wait for the window to exist, then bring it to the foreground so input works immediately.
$deadline = (Get-Date).AddMinutes(3)
while ((Get-Date) -lt $deadline -and -not $proc.HasExited) {
	Start-Sleep -Milliseconds 500
	$proc.Refresh()
	if ($proc.MainWindowHandle -ne 0) { break }
}

if (-not $proc.HasExited -and $proc.MainWindowHandle -ne 0) {
	Start-Sleep -Seconds 1
	$hwnd = $proc.MainWindowHandle
	[void][DWFocus]::ShowWindow($hwnd, 9)
	$fg = [DWFocus]::GetForegroundWindow()
	$fgThread = [DWFocus]::GetWindowThreadProcessId($fg, [IntPtr]::Zero)
	[void][DWFocus]::AttachThreadInput([DWFocus]::GetCurrentThreadId(), $fgThread, $true)
	[void][DWFocus]::SetForegroundWindow($hwnd)
	[void][DWFocus]::AttachThreadInput([DWFocus]::GetCurrentThreadId(), $fgThread, $false)
	Write-Host "Game window focused. Click inside the window if the mouse is not captured."
}

# Wait for the game to close (Ctrl+C in this console also works).
if (-not $proc.HasExited) { $proc.WaitForExit() }
