"""Resave the star blueprint and PCG graph, then retire the unreferenced red material."""
import unreal as u
from pathlib import Path
import json

items='/Game/WJYcomponent/MemoryItems'
graph_path='/Game/WJYcomponent/MemoryAI/DANGO/PCG/PCG_RoomMemoryPopulation'
lib=u.EditorAssetLibrary
graph=lib.load_asset(graph_path)
assert graph
removed=u.MemoryPCGSetup.migrate_star_spawn_settings(graph)
assert removed>=0 and u.MemoryPCGSetup.migrate_star_spawn_settings(graph)==0
assert lib.save_loaded_asset(graph,False)

star=lib.load_asset(items+'/BP_MemoryFragment')
material=lib.load_asset(items+'/M_MemoryStar_Yellow')
assert star and material
u.BlueprintEditorLibrary.compile_blueprint(star)
visual=u.get_default_object(star.generated_class()).get_editor_property('item_mesh')
assert visual.get_editor_property('static_mesh')
visual.set_material(0,material)
assert lib.save_loaded_asset(star,False)

old=items+'/M_MemoryStar_Red'
if lib.does_asset_exist(old):
 registry=u.AssetRegistryHelpers.get_asset_registry()
 registry.search_all_assets(True)
 references=lib.find_package_referencers_for_asset(old,True)
 assert not references, list(references)
 assert lib.delete_asset(old)
assert not lib.does_asset_exist(old)

world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
check=u.MemoryItemsSetup.run_checks(world)
assert check.startswith('PASS'),check
report={'graph':graph_path,'old_overrides_removed':removed,'material':material.get_path_name(),'pickup':check}
(Path(u.Paths.project_saved_dir())/'MemoryStars_pickup_migration.json').write_text(json.dumps(report,indent=2),encoding='utf8')
print('MEMORY_STARS_MIGRATED '+json.dumps(report),flush=True)

