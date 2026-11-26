import unreal,os,json
ROOT=os.path.abspath(unreal.Paths.project_dir());BASE='/Game/WJYcomponent/MemoryAI'
AT=unreal.AssetToolsHelpers.get_asset_tools();REG=unreal.AssetRegistryHelpers.get_asset_registry()
report={'models':{},'animations':{},'logic_checks':None}
for name in ('Ghost','Hywirl'):
    opts=unreal.FbxImportUI()
    opts.set_editor_property('import_as_skeletal',True)
    opts.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    opts.set_editor_property('import_mesh',True)
    opts.set_editor_property('import_animations',True)
    opts.set_editor_property('import_materials',False)
    opts.set_editor_property('import_textures',False)
    opts.skeletal_mesh_import_data.set_editor_property('import_uniform_scale',1.0)
    task=unreal.AssetImportTask()
    task.filename=os.path.join(ROOT,'Content/WJYcomponent/MemoryAI/SourceModels',name+'.fbx')
    task.destination_path=BASE+'/Models/'+name
    task.destination_name='SK_'+name
    task.automated=True;task.save=True;task.replace_existing=True;task.options=opts
    AT.import_asset_tasks([task])
    print('MODEL_IMPORTED',name,task.imported_object_paths)
    models=[unreal.load_asset(p) for p in task.imported_object_paths]
    mesh=next(m for m in models if isinstance(m,unreal.SkeletalMesh))
    report['models'][name]=mesh.get_path_name()
    REG.search_all_assets(True)
    anims=[unreal.load_asset(a.object_path) if hasattr(a,'object_path') else unreal.load_asset(str(a.package_name)+'.'+str(a.asset_name)) for a in REG.get_assets_by_path(BASE+'/Models/'+name,recursive=True) if str(a.asset_class_path.asset_name)=='AnimSequence']
    report['animations'][name]=[a.get_path_name() for a in anims]
task=unreal.AssetImportTask();task.filename=os.path.join(ROOT,'Content/WJYcomponent/MemoryAI/SourceModels/Atlas_Monsters.png');task.destination_path=BASE+'/Textures';task.destination_name='T_Monsters_Atlas';task.automated=True;task.save=True;AT.import_asset_tasks([task])
texture=unreal.load_asset(BASE+'/Textures/T_Monsters_Atlas')
MEL=unreal.MaterialEditingLibrary
for name,tint,glow in [('Ghost',unreal.LinearColor(1,1,1,1),.25),('Tuanzi',unreal.LinearColor(.6,1,1,1),1.4)]:
    mat=unreal.load_asset(BASE+'/Materials/M_'+name) or AT.create_asset('M_'+name,BASE+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    MEL.delete_all_material_expressions(mat)
    tex=MEL.create_material_expression(mat,unreal.MaterialExpressionTextureSample,0,0);tex.texture=texture
    col=MEL.create_material_expression(mat,unreal.MaterialExpressionVectorParameter,0,180);col.set_editor_property('parameter_name','Tint');col.set_editor_property('default_value',tint)
    mul=MEL.create_material_expression(mat,unreal.MaterialExpressionMultiply,220,0)
    MEL.connect_material_expressions(tex,'RGB',mul,'A');MEL.connect_material_expressions(col,'',mul,'B');MEL.connect_material_property(mul,'',unreal.MaterialProperty.MP_BASE_COLOR)
    emission=MEL.create_material_expression(mat,unreal.MaterialExpressionMultiply,440,180);emission.set_editor_property('const_b',glow)
    MEL.connect_material_expressions(mul,'',emission,'A');MEL.connect_material_property(emission,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough=MEL.create_material_expression(mat,unreal.MaterialExpressionConstant,300,400);rough.set_editor_property('r',.7);MEL.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(mat);unreal.EditorAssetLibrary.save_loaded_asset(mat)
def blueprint(name,parent):
    existing=unreal.load_asset(BASE+'/Blueprints/'+name)
    if existing:return existing
    factory=unreal.BlueprintFactory();factory.set_editor_property('parent_class',parent)
    return AT.create_asset(name,BASE+'/Blueprints',unreal.Blueprint,factory)
SS=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);LIB=unreal.SubobjectDataBlueprintFunctionLibrary
for name,model,parent,mat in [('BP_ForgettingShadow','Ghost',unreal.ForgettingShadow, 'Ghost'),('BP_Tuanzi','Hywirl',unreal.TuanziCompanion,'Tuanzi')]:
    bp=blueprint(name,parent)
    for h in SS.k2_gather_subobject_data_for_blueprint(bp):
        c=LIB.get_object(SS.k2_find_subobject_data_from_handle(h))
        if isinstance(c,unreal.SkeletalMeshComponent) and c.get_name().startswith('SpiritVisual'):
            mesh=unreal.load_asset(report['models'][model]);c.set_skeletal_mesh_asset(mesh)
            material=unreal.load_asset(BASE+'/Materials/M_'+mat)
            for i in range(max(1,len(mesh.materials))):c.set_material(i,material)
            anims=report['animations'][model]
            if anims:
                path=next((a for a in anims if 'idle' in a.lower()),anims[0]);c.override_animation_data(unreal.load_asset(path),True,True,0,1)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp);unreal.EditorAssetLibrary.save_loaded_asset(bp)
spawner=blueprint('BP_MemoryAISpawner',unreal.MemoryAISpawner)
cdo=unreal.get_default_object(spawner.generated_class())
cdo.set_editor_property('shadow_class',unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/Blueprints/BP_ForgettingShadow'))
cdo.set_editor_property('companion_class',unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/Blueprints/BP_Tuanzi'))
unreal.BlueprintEditorLibrary.compile_blueprint(spawner);unreal.EditorAssetLibrary.save_loaded_asset(spawner)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
ES=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors=ES.get_all_level_actors();before=[a.get_path_name() for a in actors]
nav=next((a for a in actors if a.get_actor_label()=='MemoryAI_NavigationBounds'),None)
if not nav:nav=unreal.MemoryAISetup.add_navigation_bounds(unreal.Vector(0,0,0),unreal.Vector(18000,18000,2500))
assert nav,'Navigation bounds could not be created'
actor=next((a for a in actors if a.get_actor_label()=='MemoryAI_Spawner'),None)
if not actor:
    actor=ES.spawn_actor_from_class(unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/Blueprints/BP_MemoryAISpawner'),unreal.Vector(0,0,0))
    actor.set_actor_label('MemoryAI_Spawner')
actor.set_editor_property('shadow_class',unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/Blueprints/BP_ForgettingShadow'))
actor.set_editor_property('companion_class',unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/Blueprints/BP_Tuanzi'))
report['logic_checks']=unreal.MemoryAISetup.run_logic_checks(world)
assert report['logic_checks'].startswith('PASS'),report['logic_checks']
assert all(p in [a.get_path_name() for a in ES.get_all_level_actors()] for p in before),'Original actors changed'
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ThirdPerson/Lvl_ThirdPerson')
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
os.makedirs(os.path.join(ROOT,'Saved'),exist_ok=True)
json.dump(report,open(os.path.join(ROOT,'Saved/MemoryAI_install_report.json'),'w'),ensure_ascii=False,indent=2)
print('MEMORY_AI_INSTALLED',json.dumps(report),flush=True)
