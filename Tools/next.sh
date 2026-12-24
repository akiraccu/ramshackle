#!/bin/bash
# Usage: next.sh [island] [props] [icons] [sounds] [assets] [level] [test] [match] [tour] [package]. Always compiles first; stops at the first failure.
# MATS and PROPS limit "assets" to some materials and props, by name.
export MSYS_NO_PATHCONV=1
cd "$(dirname "$0")/.."
ED="${UE_ROOT}/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
clean() { sed 's/^\[[^]]*\]\[[^]]*\]//'; }
show() { grep -E 'RAM |LogPython: Error|Traceback|Failed to compile Material|Fatal error' "$1" | grep -vE 'RAM used|RAM height' | clean; }
script() { timeout 240 "$ED" 'R:\Ramshackle\Ramshackle.uproject' -run=pythonscript -script="R:\\Ramshackle\\Tools\\unreal\\$1" -unattended -nosplash -nosound -AllowCommandletRendering -stdout -FullStdOutLogOutput > "Tools/logs/$2.log" 2>&1; show "Tools/logs/$2.log"; echo "$2 (${SECONDS}s)"; if grep -q 'LogPython: Error' "Tools/logs/$2.log"; then echo "$2 FAILED"; exit 1; fi; }
powershell.exe -NoProfile -Command "& '${UE_ROOT}\Engine\Build\BatchFiles\Build.bat' RamshackleEditor Win64 Development '-Project=R:\Ramshackle\Ramshackle.uproject' -WaitMutex -NoHotReloadFromIDE; exit \$LASTEXITCODE" > Tools/build.log 2>&1 || { echo "BUILD FAILED"; grep -E 'error|Error:' Tools/build.log | sort -u | head -40; exit 1; }
echo "BUILD OK (${SECONDS}s)"
if [[ " $* " == *" island "* ]]; then
  python Tools/build_island.py Tools/island > Tools/logs/island.log 2>&1 || { tail -5 Tools/logs/island.log; exit 1; }
  cp Tools/island/layout.json Tools/island/scenery.json Tools/island/map.png Content/Ramshackle/Data/; tail -16 Tools/logs/island.log; echo "island (${SECONDS}s)"
fi
if [[ " $* " == *" props "* ]]; then
  "/c/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup -P Tools/blender/make_props.py -- Tools/models Tools/shots/props.png > Tools/logs/blender.log 2>&1
  grep -E 'Error|Traceback' Tools/logs/blender.log && exit 1; echo "props modelled: $(grep -c 'RAM ' Tools/logs/blender.log) (${SECONDS}s)"
fi
if [[ " $* " == *" icons "* ]]; then
  "/c/Program Files/Blender Foundation/Blender 5.2/blender.exe" -b --factory-startup -P Tools/blender/make_icons.py -- Tools/models Content/Ramshackle/Data/icons > Tools/logs/icons.log 2>&1
  grep -E 'Error|Traceback' Tools/logs/icons.log && exit 1; echo "icons (${SECONDS}s)"
fi
if [[ " $* " == *" sounds "* ]]; then
  python Tools/make_sounds.py Tools/sounds > Tools/logs/sounds.log 2>&1 || { tail -5 Tools/logs/sounds.log; exit 1; }
  script "import_sounds.py" sounds_import
fi
if [[ " $* " == *" assets "* ]]; then
  script "make_materials.py $MATS" materials
  script "import_props.py $PROPS" import
fi
if [[ " $* " == *" level "* ]]; then
  timeout 240 "$ED" 'R:\Ramshackle\Ramshackle.uproject' -ExecCmds="py R:/Ramshackle/Tools/unreal/make_map.py" -RenderOffscreen -unattended -nosplash -nosound -stdout -FullStdOutLogOutput > Tools/logs/map.log 2>&1; show Tools/logs/map.log; echo "level (${SECONDS}s)"
fi
if [[ " $* " == *" test "* ]]; then
  timeout 200 "$ED" 'R:\Ramshackle\Ramshackle.uproject' -ExecCmds="Automation RunTests Ramshackle;Quit" -nullrhi -unattended -nosplash -nosound -stdout -FullStdOutLogOutput > Tools/logs/tests.log 2>&1
  grep -oE 'Test Completed\. Result=\{[A-Za-z]+\} Name=\{[^}]*\}|LogAutomationController: Error.*' Tools/logs/tests.log
  echo "tests passed: $(grep -c 'Result={Success}' Tools/logs/tests.log) (${SECONDS}s)"; grep -q 'Result={Fail' Tools/logs/tests.log && exit 1
fi
if [[ " $* " == *" match "* ]]; then
  timeout 240 "$ED" 'R:\Ramshackle\Ramshackle.uproject' /Game/Ramshackle/Maps/Island -game -nullrhi -RamBotsOnly -RamSpeed=4 -unattended -nosplash -nosound -stdout -FullStdOutLogOutput > Tools/logs/match.log 2>&1; echo "match exit $? (${SECONDS}s)"
  M=Tools/logs/match_short.log
  grep -E 'LogRamshackle|Fatal error|Assertion failed|Ensure condition failed|LogScript: Error' Tools/logs/match.log | clean > $M
  grep -q 'Match: ' $M || { echo "NO MATCH WAS PLAYED"; grep -E 'Error' Tools/logs/match.log | clean | head -5; exit 1; }
  grep -vE 'Landed|Body mesh|is out' $M | head -16; echo ...; grep -vE 'Landed|Body mesh|is out' $M | tail -8
  echo "landed from the drop: $(grep -c 'from the drop' $M), beaten by a shot: $(grep -c 'took out' $M), lost to falls or ash: $(grep -c 'lost to the island' $M)"
fi
if [[ " $* " == *" tour "* ]]; then
  rm -f Tools/shots/tour_*.png
  timeout 200 "$ED" 'R:\Ramshackle\Ramshackle.uproject' /Game/Ramshackle/Maps/Island -game -RamTour $TOURARGS -RenderOffscreen -windowed -ResX=1920 -ResY=1080 -ForceRes -unattended -nosplash -nosound -stdout -FullStdOutLogOutput > Tools/logs/tour.log 2>&1; echo "tour exit $? (${SECONDS}s)"
  grep -E 'Tour |Loot:|Scenery:|MISSING|No bone|Fatal error|Assertion failed|Ensure condition failed' Tools/logs/tour.log | clean
  grep -q 'Tour finished' Tools/logs/tour.log || { echo "TOUR DID NOT FINISH"; exit 1; }
  ls Tools/shots/tour_*.png | wc -l
fi
if [[ " $* " == *" package "* ]]; then
  # A standalone game in Build/Windows, with every shader compiled ahead of time.
  powershell.exe -NoProfile -Command "& '${UE_ROOT}\Engine\Build\BatchFiles\RunUAT.bat' BuildCookRun '-project=R:\Ramshackle\Ramshackle.uproject' -noP4 -platform=Win64 -clientconfig=${CONFIG:-Development} -build -cook -stage -pak -iostore -archive '-archivedirectory=R:\Ramshackle\Build' -utf8output -unattended; exit \$LASTEXITCODE" > Tools/logs/package.log 2>&1
  CODE=$?; grep -E 'BUILD SUCCESSFUL|BUILD FAILED|error C[0-9]|LogCook: Error|Error: |Failure -|ERROR:' Tools/logs/package.log | sort -u | head -20; echo "package exit $CODE (${SECONDS}s)"
  du -sh Build/Windows 2>/dev/null; exit $CODE
fi
