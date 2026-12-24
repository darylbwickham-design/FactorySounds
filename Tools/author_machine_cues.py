"""Import the authored motor loop and the two captioned transitions."""

import json
from pathlib import Path
import unreal as ue

owner = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Mods/FactorySounds"
caption = {
    "ConstructorStart": "Constructor motor starts",
    "ConstructorRun": "",
    "ConstructorStop": "Constructor motor winds down",
}
for name, line in caption.items():
    path = f"/FactorySounds/Audio/{name}"
    if not ue.EditorAssetLibrary.does_asset_exist(path):
        task = ue.AssetImportTask()
        task.set_editor_property("filename", str(owner / "Developer" / f"{name}.wav"))
        task.set_editor_property("destination_path", "/FactorySounds/Audio")
        task.set_editor_property("automated", True)
        task.set_editor_property("save", True)
        ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    wave = ue.EditorAssetLibrary.load_asset(path)
    if wave is None:
        raise RuntimeError(f"Missing audio asset: {name}")
    wave.set_editor_property("sound_asset_compression_type", ue.SoundAssetCompressionType.PCM)
    wave.set_editor_property("looping", name == "ConstructorRun")
    if line:
        wave.set_editor_property("subtitles", [ue.SubtitleCue(text=line, time=0.0)])
        wave.set_editor_property("subtitle_priority", 0.1)
    if not ue.EditorAssetLibrary.save_loaded_asset(wave, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save audio asset: {name}")

registry = ue.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous(["/FactorySounds/Audio"], True)
options = ue.AssetRegistryDependencyOptions(include_soft_package_references=True,
                                            include_hard_package_references=True)
references = {}
for name in caption:
    path = f"/FactorySounds/Audio/{name}"
    dependencies = [str(dep) for dep in registry.get_dependencies(path, options) or []]
    if any(not dep.startswith(("/Script/", "/Engine/")) for dep in dependencies):
        raise RuntimeError(f"Unexpected package links for {name}: {dependencies}")
    references[path] = dependencies
(owner / "Developer/editor-references.json").write_text(json.dumps(references, indent=2), encoding="utf-8")
ue.log("Factory Sounds machine cues authored")
