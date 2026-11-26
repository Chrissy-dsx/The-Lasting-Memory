"""Install real Behavior Tree/Blackboard assets and the state signal material.
Run with the target project's editor after compiling MemoryAI. Idempotent.
"""
import unreal
result=unreal.MemoryBehaviorSetup.install_v13_behavior_assets()
assert result.startswith('PASS'),result
for name in ('BB_ForgettingShadow_V13','BT_ForgettingShadow_V13'):
    path='/Game/WJYcomponent/AI/'+name
    asset=unreal.load_asset(path)
    assert asset,path
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset),path
path='/Game/WJYcomponent/AI/M_V13_AISignal'
material=unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not material:
    material=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_V13_AISignal','/Game/WJYcomponent/AI',unreal.Material,unreal.MaterialFactoryNew())
assert material
ml=unreal.MaterialEditingLibrary
ml.delete_all_material_expressions(material)
material.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('two_sided',True)
vertex=ml.create_material_expression(material,unreal.MaterialExpressionVertexColor,-550,0)
tint=ml.create_material_expression(material,unreal.MaterialExpressionVectorParameter,-550,200)
tint.set_editor_property('parameter_name','Tint');tint.set_editor_property('default_value',unreal.LinearColor(.75,.8,.85,1))
color=ml.create_material_expression(material,unreal.MaterialExpressionMultiply,-200,0)
ml.connect_material_expressions(vertex,'RGB',color,'A');ml.connect_material_expressions(tint,'RGB',color,'B')
ml.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
alpha=ml.create_material_expression(material,unreal.MaterialExpressionScalarParameter,-550,400)
alpha.set_editor_property('parameter_name','Opacity');alpha.set_editor_property('default_value',.25)
opacity=ml.create_material_expression(material,unreal.MaterialExpressionMultiply,-200,300)
ml.connect_material_expressions(vertex,'A',opacity,'A');ml.connect_material_expressions(alpha,'',opacity,'B')
ml.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY)
ml.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material)
print('MEMORY_V13_BEHAVIOR_ASSETS '+result+' signal_material=1',flush=True)
