import unreal,os,math,json
root=os.path.abspath(unreal.Paths.project_dir());base='/Game/WJYcomponent/MemoryItems'
source=os.path.join(root,'Content/WJYcomponent/MemoryItems/SourceModels');os.makedirs(source,exist_ok=True)
points=[(math.cos(math.pi/2+i*math.pi/5)*(40 if i%2==0 else 17),math.sin(math.pi/2+i*math.pi/5)*(40 if i%2==0 else 17)) for i in range(10)]
bottom=min(p[1] for p in points)
obj=['# Original five-point memory star, created for PCG1. Units: centimetres.']
for z in [-5,5]:
    for x,y in points:obj.append(f'v {x:.6f} {y-bottom:.6f} {z:.6f}')
obj+=['v 0 %.6f -5'%(-bottom),'v 0 %.6f 5'%(-bottom)]
for i in range(10):
    j=(i+1)%10
    obj += [f'f 21 {j+1} {i+1}',f'f 22 {i+11} {j+11}',f'f {i+1} {j+1} {j+11}',f'f {i+1} {j+11} {i+11}']
filename=os.path.join(source,'MemoryStar.obj');open(filename,'w').write('\n'.join(obj)+'\n')
at=unreal.AssetToolsHelpers.get_asset_tools()
mesh=unreal.load_asset(base+'/SM_MemoryStar')
if not mesh:
    task=unreal.AssetImportTask();task.filename=filename;task.destination_path=base;task.destination_name='SM_MemoryStar';task.automated=True;task.save=True
    opts=unreal.FbxImportUI();opts.set_editor_property('import_as_skeletal',False);opts.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_STATIC_MESH);opts.set_editor_property('automated_import_should_detect_type',False);opts.set_editor_property('import_materials',False);opts.set_editor_property('import_textures',False)
    task.options=opts;at.import_asset_tasks([task]);mesh=unreal.load_asset(base+'/SM_MemoryStar')
assert isinstance(mesh,unreal.StaticMesh)
asset_lib=unreal.EditorAssetLibrary
material_paths=[base+'/M_MemoryStar',base+'/M_MemoryStar_Yellow']
mat=next((asset_lib.load_asset(path) for path in material_paths if asset_lib.does_asset_exist(path)),None)
if not mat:
    mel=unreal.MaterialEditingLibrary
    mat=at.create_asset('M_MemoryStar',base,unreal.Material,unreal.MaterialFactoryNew())
    col=mel.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-300,0);col.set_editor_property('constant',unreal.LinearColor(1,.78,.005,1));mel.connect_material_property(col,'',unreal.MaterialProperty.MP_BASE_COLOR)
    rough=mel.create_material_expression(mat,unreal.MaterialExpressionConstant,-300,150);rough.set_editor_property('r',.55);mel.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(mat);assert asset_lib.save_loaded_asset(mat)
bp=unreal.load_asset(base+'/BP_MemoryFragment')
if not bp:
    factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',unreal.MemoryFragment);bp=at.create_asset('BP_MemoryFragment',base,unreal.Blueprint,factory)
ss=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);lib=unreal.SubobjectDataBlueprintFunctionLibrary
bounds=mesh.get_bounds();rotation=unreal.Rotator()
if bounds.box_extent.z<min(bounds.box_extent.x,bounds.box_extent.y):rotation=unreal.Rotator(roll=90)
transform=unreal.Transform(rotation=rotation)
corners=[unreal.MathLibrary.transform_location(transform,bounds.origin+unreal.Vector(x*bounds.box_extent.x,y*bounds.box_extent.y,z*bounds.box_extent.z)) for x in [-1,1] for y in [-1,1] for z in [-1,1]]
minimum=min(p.z for p in corners)
found=False
for h in ss.k2_gather_subobject_data_for_blueprint(bp):
    component=lib.get_object(ss.k2_find_subobject_data_from_handle(h))
    if isinstance(component,unreal.StaticMeshComponent) and component.get_name().startswith('ItemMesh'):
        component.set_static_mesh(mesh);component.set_relative_rotation(rotation,False,False);component.set_relative_location(unreal.Vector(0,0,-minimum),False,False);found=True
assert found
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo=unreal.get_default_object(bp.generated_class())
visual=cdo.get_editor_property('item_mesh')
visual.set_static_mesh(mesh)
visual.set_editor_property('relative_rotation',rotation)
visual.set_editor_property('relative_location',unreal.Vector(0,0,-minimum))
if not visual.get_material(0):visual.set_material(0,mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
spawner=unreal.load_asset('/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_MemoryAISpawner');unreal.BlueprintEditorLibrary.compile_blueprint(spawner)
defaults=unreal.get_default_object(spawner.generated_class());defaults.set_editor_property('fragment_class',bp.generated_class());defaults.set_editor_property('spawn_memory_fragments',True);assert unreal.EditorAssetLibrary.save_loaded_asset(spawner)
for path in ['/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_Tuanzi','/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow']:
    role=unreal.load_asset(path);unreal.BlueprintEditorLibrary.compile_blueprint(role);assert unreal.EditorAssetLibrary.save_loaded_asset(role)
catalog=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/DA_RoomPlacementCatalog');generator=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/GENERATER')
install=unreal.MemoryRoomPlanner.install_planner(generator,catalog,unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/roomFJH1'),unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/end-wall'))
assert install.startswith('PASS'),install
assert unreal.EditorAssetLibrary.save_loaded_asset(catalog);assert unreal.EditorAssetLibrary.save_loaded_asset(generator)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
report={'mesh':mesh.get_path_name(),'blueprint':bp.get_path_name(),'pickup_checks':unreal.MemoryItemsSetup.run_checks(world),'room_interval':catalog.get_editor_property('spawn_interval'),'planning_checks':unreal.MemoryRoomPlanner.validate_plans(catalog,1000,10)}
assert report['pickup_checks'].startswith('PASS') and report['planning_checks'].startswith('PASS'),report
json.dump(report,open(os.path.join(root,'Saved/MemoryItems_install_validation.json'),'w'),indent=2)
print('MEMORY_ITEMS_INSTALLED',json.dumps(report),flush=True)
