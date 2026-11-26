import unreal,os,json
ROOT=os.path.abspath(unreal.Paths.project_dir());BASE='/Game/WJYcomponent/MemoryAI'
REG=unreal.AssetRegistryHelpers.get_asset_registry();REG.search_all_assets(True)
generator=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/GENERATER')
names=['MASTER-ROOM','roomChristmas','roomWJY1','roomWJY2','roomWJY3','roomWJY4','roomFJH1','roomFJH2','roomFJH3','room_Sun02','room_Sun03','room_Sun04','memory-ROOM_Child1','memory-ROOM_Child2','memory-ROOM_Childcorrider1']
rooms=[unreal.load_asset('/Game/PROCEEDDURALDUNGEON/'+n) for n in names]
rooms=[r for r in rooms if r]
result={'repair':unreal.MemoryAISetup.repair_room_generation(generator,rooms),'imports':[]}
print('ROOM_GENERATION_REPAIR',result['repair'],flush=True)
assert not result['repair'].startswith('FAIL'),result
for asset in [generator]+rooms:assert unreal.EditorAssetLibrary.save_loaded_asset(asset)
AT=unreal.AssetToolsHelpers.get_asset_tools()
plan=json.load(open(os.path.join(ROOT,'Scripts/MemoryAI/candidate_models_plan.json'),encoding='utf-8'))
for group in plan['groups']:
    for file in group['files']:
        if not file['target'].lower().endswith('.fbx'):continue
        name=os.path.splitext(os.path.basename(file['target']))[0]
        destination=BASE+'/Models/'+group['label']+'/'+name
        opts=unreal.FbxImportUI()
        opts.set_editor_property('import_as_skeletal',True)
        opts.set_editor_property('mesh_type_to_import',unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        opts.set_editor_property('automated_import_should_detect_type',False)
        opts.set_editor_property('import_mesh',True)
        opts.set_editor_property('import_animations',True)
        opts.set_editor_property('import_materials',True)
        opts.set_editor_property('import_textures',True)
        task=unreal.AssetImportTask();task.filename=file['target'];task.destination_path=destination;task.destination_name='SK_'+name
        task.automated=True;task.save=True;task.replace_existing=False;task.options=opts
        existing=unreal.load_asset(destination+'/SK_'+name)
        if not existing:
            AT.import_asset_tasks([task])
            existing=unreal.load_asset(destination+'/SK_'+name)
        assert isinstance(existing,(unreal.SkeletalMesh,unreal.StaticMesh)),('Missing imported mesh',name,task.imported_object_paths)
        REG.search_all_assets(True)
        animations=[str(a.package_name)+'.'+str(a.asset_name) for a in REG.get_assets_by_path(destination,recursive=True) if str(a.asset_class_path.asset_name)=='AnimSequence']
        result['imports'].append({'name':name,'mesh':existing.get_path_name(),'animations':animations,'source':file['target']})
        print('CANDIDATE_IMPORTED',name,existing.get_path_name(),len(animations),flush=True)
        json.dump(result,open(os.path.join(ROOT,'Saved/RoomGenerationFix_import_report.json'),'w'),ensure_ascii=False,indent=2)
assert len(result['imports'])==23,len(result['imports'])
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
ES=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for i,n in enumerate(names):
    cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/'+n)
    if not cls:continue
    actor=ES.spawn_actor_from_class(cls,unreal.Vector(100000+i*10000,100000,10000))
    for box in actor.get_components_by_class(unreal.BoxComponent):
        if box.get_name().startswith('overlapbox'):
            assert box.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY,(n,box.get_collision_enabled())
    ES.destroy_actor(actor)
# Do not save the map after transient validation instances.
print('ROOM_GENERATION_FIX_AND_23_MODELS_PASS',flush=True)
