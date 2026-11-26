import unreal,json,os
root=os.path.abspath(unreal.Paths.project_dir());base='/Game/WJYcomponent/MemoryAI'
reg=unreal.AssetRegistryHelpers.get_asset_registry()
report={}
for role,folder in [('BP_Tuanzi','Candidates_Monsters/Chicken'),('BP_ForgettingShadow','Candidates_Zombies/Zombie')]:
    bp=unreal.load_asset(base+'/Blueprints/'+role)
    comp=unreal.get_default_object(bp.generated_class()).get_editor_property('spirit_visual')
    mesh=comp.get_editor_property('skeletal_mesh_asset')
    data={'mesh':mesh.get_path_name(),'overrides':[m.get_path_name() if m else None for m in comp.get_editor_property('override_materials')],'assets':[],'slots':[]}
    for a in reg.get_assets_by_path(base+'/Models/'+folder,recursive=True):
        data['assets'].append({'name':str(a.asset_name),'class':str(a.asset_class_path.asset_name)})
    for slot in mesh.materials:
        mat=slot.material_interface
        data['slots'].append({'material':mat.get_path_name() if mat else None,'textures':[t.get_path_name() for t in unreal.MaterialEditingLibrary.get_used_textures(mat)] if isinstance(mat,unreal.Material) else []})
    report[role]=data
json.dump(report,open(os.path.join(root,'Saved/MemoryAI_material_inspection.json'),'w'),indent=2)
print('MEMORY_AI_MATERIAL_INSPECTION_DONE')
