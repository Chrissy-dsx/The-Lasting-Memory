import unreal, os, json

folder='/Game/WJYcomponent/MemoryItems/UI'
unreal.EditorAssetLibrary.make_directory(folder)
path=folder+'/M_MemoryInventoryIcon'
mat=unreal.load_asset(path)
if not mat:
    mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_MemoryInventoryIcon',folder,unreal.Material,unreal.MaterialFactoryNew())
mat.set_editor_property('material_domain',unreal.MaterialDomain.MD_SURFACE)
mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
tex=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionTextureSampleParameter2D,-400,0)
tex.set_editor_property('parameter_name','IconTexture')
tex.set_editor_property('texture',unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture'))
inverse=unreal.MaterialEditingLibrary.create_material_expression(mat,unreal.MaterialExpressionOneMinus,-150,180)
assert unreal.MaterialEditingLibrary.connect_material_expressions(tex,'A',inverse,'')
assert unreal.MaterialEditingLibrary.connect_material_property(tex,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert unreal.MaterialEditingLibrary.connect_material_property(inverse,'',unreal.MaterialProperty.MP_OPACITY)
unreal.MaterialEditingLibrary.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat,False)
print('MEMORY_FIRST_PERSON_INVENTORY_INSTALLED '+mat.get_path_name(),flush=True)
