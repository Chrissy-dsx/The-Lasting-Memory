import unreal,os,json
root=os.path.abspath(unreal.Paths.project_dir());base='/Game/WJYcomponent/MemoryAI';report={}
for role,name,folder in [('BP_Tuanzi','Chicken','Candidates_Monsters/Chicken'),('BP_ForgettingShadow','Zombie','Candidates_Zombies/Zombie')]:
    comp=unreal.get_default_object(unreal.load_asset(base+'/Blueprints/'+role).generated_class()).get_editor_property('spirit_visual')
    texture=unreal.load_asset(base+'/Textures/T_'+name+'_Original_BaseColor')
    mesh=comp.get_editor_property('skeletal_mesh_asset');mat=comp.get_material(0)
    assert mesh.get_name()=='SK_'+name
    assert mat==unreal.load_asset(base+'/Models/'+folder+'/Texture')
    assert isinstance(texture,unreal.Texture2D)
    color_input=unreal.MaterialEditingLibrary.get_material_property_input_node(mat,unreal.MaterialProperty.MP_BASE_COLOR)
    assert isinstance(color_input,unreal.MaterialExpressionTextureSample)
    assert color_input.get_editor_property('texture')==texture
    assert mesh.materials[0].material_interface==mat
    report[role]={'mesh':mesh.get_path_name(),'material':mat.get_path_name(),'texture':texture.get_path_name(),'srgb':texture.get_editor_property('srgb')}
json.dump(report,open(os.path.join(root,'Saved/MemoryAI_original_role_textures_validation.json'),'w'),indent=2)
print('ORIGINAL_ROLE_TEXTURES_VALIDATED',json.dumps(report),flush=True)
