# Finds the Unreal Engine 5.9 folder. Set the UE_ROOT environment variable to skip the search.
function Find-Unreal {
    $places = @()
    if ($env:UE_ROOT) { $places += $env:UE_ROOT }
    $list = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $list) {
        try { (Get-Content -LiteralPath $list -Raw | ConvertFrom-Json).InstallationList | Where-Object { $_.AppName -eq 'UE_5.9' } | ForEach-Object { $places += $_.InstallLocation } } catch { }
    }
    $key = Get-ItemProperty -Path 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue
    if ($key) { $places += $key.InstalledDirectory }
    $places += "$env:ProgramFiles\Epic Games\UE_5.9", "$env:USERPROFILE\Epic Games\UE_5.9"
    foreach ($p in $places) { if ($p -and (Test-Path -LiteralPath (Join-Path $p 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'))) { return $p } }
    $p = (Read-Host 'Unreal Engine 5.9 was not found. Paste the path of its folder (the one named UE_5.9)').Trim('"', ' ')
    if ($p -and (Test-Path -LiteralPath (Join-Path $p 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'))) { return $p }
    throw 'Unreal Engine 5.9 was not found there. Install it from the Epic Games Launcher, then run this again.'
}
function Find-Mannequins([string]$Unreal) {
    $m = Join-Path $Unreal 'Templates\TemplateResources\High\Characters\Content\Mannequins'
    if (-not (Test-Path -LiteralPath (Join-Path $m 'Meshes\SKM_Manny_Simple.uasset'))) { throw "The mannequin files are missing from $Unreal. In the Epic Games Launcher open the options of Unreal Engine 5.9, tick 'Templates and Feature Packs', then run this again." }
    return $m
}
