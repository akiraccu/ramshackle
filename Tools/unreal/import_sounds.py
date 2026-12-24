"""Imports the synthesised sounds; anything named Loop_ repeats."""
import glob, os
import unreal

lib, dest = unreal.EditorAssetLibrary, "/Game/Ramshackle/Sounds"
files = sorted(glob.glob("R:/Ramshackle/Tools/sounds/*.wav"))
tasks = []
for file in files:
    task = unreal.AssetImportTask()
    for key, value in dict(filename=file, destination_path=dest, automated=True, replace_existing=True, save=True).items():
        task.set_editor_property(key, value)
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
good = 0
for file in files:
    name = os.path.splitext(os.path.basename(file))[0]
    wave = lib.load_asset(f"{dest}/{name}") if lib.does_asset_exist(f"{dest}/{name}") else None
    if not isinstance(wave, unreal.SoundWave):
        unreal.log_error(f"RAM sound {name} did not import")
        continue
    wave.set_editor_property("looping", name.startswith("Loop_"))
    lib.save_loaded_asset(wave)
    good += 1
unreal.log(f"RAM imported {good} of {len(files)} sounds")
