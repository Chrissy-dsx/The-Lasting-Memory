from collections import Counter
import json
from pathlib import Path

import unreal as u

ROOT = Path(u.Paths.project_dir()).resolve()
DEST = '/Game/WJYcomponent/Narrative/V13'
SOURCE = ROOT / 'Content/WJYcomponent/MemoryItems/V13/SourceModels/V13_Items.json'
LIB = u.EditorAssetLibrary
TOOLS = u.AssetToolsHelpers.get_asset_tools()
MEL = u.MaterialEditingLibrary

items = json.loads(SOURCE.read_text(encoding='utf-8'))
assert Counter(item['stage'] for item in items) == {1: 8, 2: 8, 3: 8}
assert Counter(item['stage'] for item in items if item['key']) == {1: 3, 2: 3, 3: 3}
assert len({item['id'] for item in items}) == len(items)

definitions = []
meshes = []
for item in items:
    mesh = u.load_asset(item['mesh'])
    assert isinstance(mesh, u.StaticMesh), item['mesh']
    assert mesh.get_num_triangles(0) > 0, item['mesh']
    meshes.append(mesh)
    row = u.MemoryItemDefinition()
    values = {
        'item_id': item['id'],
        'item_name': item['name'],
        'stage': item['stage'],
        'hidden': item['hidden'],
        'is_key_memory': item['key'],
        'pickup_line': item['pickup'],
        'detail_line': item['detail'],
        'key_memory_line': item['pickup'] if item['key'] else '',
        'mesh': mesh,
        'spawn_weight': .6 if item['key'] else 1.0,
        'display_size': float(item['size']),
    }
    for name, value in values.items():
        row.set_editor_property(name, value)
    if item['id'] in ('M_2_08', 'M_3_CrayonDrawing'):
        row.set_editor_property('display_rotation', u.Rotator(pitch=35))
    definitions.append(row)

path = DEST + '/DA_MemoryItemLibrary'
library = u.load_asset(path) if LIB.does_asset_exist(path) else None
if not library:
    factory = u.DataAssetFactory()
    factory.set_editor_property('data_asset_class', u.MemoryItemLibrary)
    library = TOOLS.create_asset('DA_MemoryItemLibrary', DEST, u.MemoryItemLibrary, factory)
assert isinstance(library, u.MemoryItemLibrary), path
library.set_editor_property('items', definitions)
assert LIB.save_loaded_asset(library)

label = u.load_asset(DEST + '/PAL_V13Game')
if isinstance(label, u.PrimaryAssetLabel):
    assets = list(label.get_editor_property('explicit_assets'))
    for asset in (library, *meshes):
        if asset not in assets:
            assets.append(asset)
    label.set_editor_property('explicit_assets', assets)
    assert LIB.save_loaded_asset(label)

silhouette_path=DEST+'/Materials/M_MemorySilhouette'
if not LIB.does_asset_exist(silhouette_path):
    silhouette=TOOLS.create_asset('M_MemorySilhouette',DEST+'/Materials',u.Material,u.MaterialFactoryNew())
    silhouette.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    grey=MEL.create_material_expression(silhouette,u.MaterialExpressionConstant3Vector,0,0)
    grey.set_editor_property('constant',u.LinearColor(.20,.18,.15,1))
    MEL.connect_material_property(grey,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(silhouette);assert LIB.save_loaded_asset(silhouette)

outline_path=DEST+'/Materials/M_MemoryOutline'
outline=u.load_asset(outline_path) if LIB.does_asset_exist(outline_path) else None
if not outline:
    outline=TOOLS.create_asset('M_MemoryOutline',DEST+'/Materials',u.Material,u.MaterialFactoryNew())
    outline.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
    expression=MEL.create_material_expression(outline,u.MaterialExpressionCustom,0,0)
    expression.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs=[];nodes=[]
    for name,texid in [('Source',u.SceneTextureId.PPI_POST_PROCESS_INPUT0),('Depth',u.SceneTextureId.PPI_SCENE_DEPTH),('Stencil',u.SceneTextureId.PPI_CUSTOM_STENCIL)]:
        node=MEL.create_material_expression(outline,u.MaterialExpressionSceneTexture,-350,len(inputs)*150);node.set_editor_property('scene_texture_id',texid)
        inp=u.CustomInput();inp.set_editor_property('input_name',name);inputs.append(inp);nodes.append(node)
    expression.set_editor_property('inputs',inputs)
    for name,node in zip(['Source','Depth','Stencil'],nodes):MEL.connect_material_expressions(node,'Color',expression,name)
    code='''float2 uv=GetDefaultSceneTextureUV(Parameters,14);
float2 px=GetSceneTextureViewSize(14).zw;
float edge=0;float id=0;
for(int x=-2;x<=2;x++)for(int y=-2;y<=2;y++) {
 float2 at=uv+float2(x,y)*px;
 float s=SceneTextureLookup(at,25,false).r;
 float d=SceneTextureLookup(at,13,false).r;
 float z=SceneTextureLookup(at,1,false).r;
 float valid=(s>0.5 && d<=z+2.0)?1:0;
 if(abs(s-Stencil.r)>0.1 && valid>0){edge=1;id=s;}
}
float3 tint=id<1.5?float3(1.0,0.67,0.16):float3(1.0,1.0,1.0);
return lerp(Source.rgb,tint,edge*0.95);'''
    expression.set_editor_property('code',code)
    MEL.connect_material_property(expression,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(outline);assert LIB.save_loaded_asset(outline)
print('V13_ITEMS_INSTALLED entries=24 stages=8/8/8 keys=3/3/3 hidden=0/0/0', flush=True)
