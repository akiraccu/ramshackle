# Copies Epic's mannequin files from your own Unreal Engine into this project.
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'find_unreal.ps1')
try {
    $from = Find-Mannequins (Find-Unreal)
    $to = Join-Path (Split-Path $PSScriptRoot) 'Content\Characters\Mannequins'
    New-Item -ItemType Directory -Force -Path $to | Out-Null
    Copy-Item -Path (Join-Path $from '*') -Destination $to -Recurse -Force
    $n = (Get-ChildItem -LiteralPath $to -Recurse -File).Count
    Write-Host "Done: $n files copied. You can open Ramshackle.uproject now."
} catch { Write-Host $_.Exception.Message -ForegroundColor Red; exit 1 }
