import unreal,os,json,shutil,datetime
root=os.path.abspath(unreal.Paths.project_dir());base='/Game/WJYcomponent/MemoryAI'
backup=os.path.join(root,'Saved','MemoryAI_MaterialBackup_'+datetime.datetime.now().strftime('%Y%m%d_%H%M%S'))
os.makedirs(backup,exist_ok=True)
at=unreal.AssetToolsHelpers.get_asset_tools();mel=unreal.MaterialEditingLibrary
report={}
for role,name,folder in [('BP_Tuanzi','Chicken','Candidates_Monsters/Chicken'),('BP_ForgettingShadow','Zombie','Candidates_Zombies/Zombie')]:
    mat=unreal.load_asset(base+'/Models/'+folder+'/Texture')
    assert isinstance(mat,unreal.Material),(name,'missing original imported material')
    shutil.copy2(os.path.join(root,'Content/WJYcomponent/MemoryAI/Models',folder,'Texture.uasset'),os.path.join(backup,name+'_Texture.uasset'))
    task=unreal.AssetImportTask()
    task.filename=os.path.join(root,'Content/WJYcomponent/MemoryAI/SourceModels/OriginalTextures',name+'_Original_BaseColor.png')
    task.destination_path=base+'/Textures';task.destination_name='T_'+name+'_Original_BaseColor'
    task.automated=True;task.save=True;task.replace_existing=True
    at.import_asset_tasks([task])
    texture=unreal.load_asset(task.destination_path+'/'+task.destination_name)
    assert isinstance(texture,unreal.Texture2D),name
    texture.set_editor_property('srgb',True)
    if name=='Zombie':texture.set_editor_property('filter',unreal.TextureFilter.TF_NEAREST)
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture)
    mel.delete_all_material_expressions(mat)
    sample=mel.create_material_expression(mat,unreal.MaterialExpressionTextureSample,-350,0)
    sample.set_editor_property('texture',texture)
    assert mel.connect_material_property(sample,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-350,160)
    rough.set_editor_property('r',0.8);mel.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    spec=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-350,280)
    spec.set_editor_property('r',0.2);mel.connect_material_property(spec,'',unreal.MaterialProperty.MP_SPECULAR)
    mat.set_editor_property('used_with_skeletal_mesh',True)
    mel.recompile_material(mat)
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
    comp=unreal.get_default_object(unreal.load_asset(base+'/Blueprints/'+role).generated_class()).get_editor_property('spirit_visual')
    assert comp.get_material(0)==mat,(role,'material override differs')
    color_input=mel.get_material_property_input_node(mat,unreal.MaterialProperty.MP_BASE_COLOR)
    assert isinstance(color_input,unreal.MaterialExpressionTextureSample)
    assert color_input.get_editor_property('texture')==texture
    report[role]={'material':mat.get_path_name(),'texture':texture.get_path_name(),'backup':backup}
json.dump(report,open(os.path.join(root,'Saved/MemoryAI_original_role_textures_install.json'),'w'),indent=2)
print('ORIGINAL_ROLE_TEXTURES_INSTALLED',json.dumps(report),flush=True)
