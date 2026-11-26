"""Import online CC0 and original meshes into the room asset tree."""
import unreal as u
from pathlib import Path
import json

stage=Path(u.Paths.project_saved_dir()).resolve()/'WJYNewRooms'
base='/Game/WJYcomponent/GrandmaLifeRooms'
lib=u.EditorAssetLibrary
at=u.AssetToolsHelpers.get_asset_tools()
outputs=json.loads((stage/'imported_meshes.json').read_text(encoding='utf8')) if (stage/'imported_meshes.json').exists() else {}
for kind,manifest in ([('Refined','refined_manifest.json')] if __import__('os').getenv('WJY_REFINED') else [('Online','online_manifest.json'),('Original','made_manifest.json')]):
 entries=json.loads((stage/manifest).read_text(encoding='utf8'))
 for alias,src in entries.items():
  folder=f'{base}/{kind}/{alias}'
  existing=[lib.load_asset(p) for p in lib.list_assets(folder,True,False)] if lib.does_directory_exist(folder) else []
  meshes=[m for m in existing if isinstance(m,u.StaticMesh)]
  if not meshes:
   pipeline=u.InterchangeGenericAssetsPipeline()
   pipeline.get_editor_property('mesh_pipeline').set_editor_property('combine_static_meshes',True)
   common=pipeline.get_editor_property('common_meshes_properties');common.set_editor_property('bake_meshes',True)
   common.set_editor_property('force_all_mesh_as_type',u.InterchangeForceMeshType.IFMT_STATIC_MESH)
   pipeline.get_editor_property('animation_pipeline').set_editor_property('import_animations',False)
   if existing:folder+='/Static'
   stack=u.InterchangePipelineStackOverride();stack.add_pipeline(pipeline)
   t=u.AssetImportTask();t.filename=str(Path(src));t.destination_path=folder;t.automated=True;t.save=True;t.options=stack
   at.import_asset_tasks([t])
   meshes=[x for x in t.get_objects() if isinstance(x,u.StaticMesh)]
  assert len(meshes)==1,(alias,[m.get_path_name() for m in meshes])
  m=meshes[0];b=m.get_bounds();outputs[alias]=m.get_path_name();outputs[alias.lower()]=m.get_path_name()
  print(f'WJY_IMPORT {alias}: {m.get_path_name()} cm {(b.box_extent.x*2,b.box_extent.y*2,b.box_extent.z*2)}',flush=True)
  (stage/'imported_meshes.json').write_text(json.dumps(outputs,indent=2),encoding='utf8')
print('WJY_IMPORT_DONE',len(outputs),flush=True)


