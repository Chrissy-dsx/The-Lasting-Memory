import unreal,os,json
ROOT=os.path.abspath(unreal.Paths.project_dir());BASE='/Game/WJYcomponent/MemoryAI'
REG=unreal.AssetRegistryHelpers.get_asset_registry();REG.search_all_assets(True)
SS=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);LIB=unreal.SubobjectDataBlueprintFunctionLibrary
report={'roles':{},'one_shadow_per_room':True}
for bp_name,folder,mesh_name in [
 ('BP_Tuanzi',BASE+'/Models/Candidates_Monsters/Chicken','SK_Chicken'),
 ('BP_ForgettingShadow',BASE+'/Models/Candidates_Zombies/Zombie','SK_Zombie')]:
    bp=unreal.load_asset(BASE+'/Blueprints/'+bp_name);mesh=unreal.load_asset(folder+'/'+mesh_name)
    assert isinstance(mesh,unreal.SkeletalMesh)
    anims=[unreal.load_asset(str(a.package_name)+'.'+str(a.asset_name)) for a in REG.get_assets_by_path(folder,recursive=True) if str(a.asset_class_path.asset_name)=='AnimSequence']
    anims=[a for a in anims if a.get_editor_property('skeleton')==mesh.get_editor_property('skeleton')]
    def choose(word):
        matching=[a for a in anims if word in a.get_name().lower()]
        return min(matching,key=lambda a:len(a.get_name())) if matching else None
    idle=choose('idle');walk=choose('walk');run=choose('run') or walk
    assert walk,'Missing walk animation for '+mesh_name
    components=[]
    for h in SS.k2_gather_subobject_data_for_blueprint(bp):
        component=LIB.get_object(SS.k2_find_subobject_data_from_handle(h))
        if isinstance(component,unreal.SkeletalMeshComponent) and component.get_name().startswith('SpiritVisual'):
            component.set_skeletal_mesh_asset(mesh)
            component.set_editor_property('override_materials',[])
            for i,slot in enumerate(mesh.materials):
                if slot.material_interface:component.set_material(i,slot.material_interface)
            component.override_animation_data(idle or walk,True,bool(idle),0,1)
            components.append(component)
    assert components,'Missing visual component '+bp_name
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    cdo=unreal.get_default_object(bp.generated_class())
    cdo.set_editor_property('idle_animation',idle)
    cdo.set_editor_property('move_animation',walk)
    cdo.set_editor_property('fast_move_animation',run)
    assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
    report['roles'][bp_name]={'mesh':mesh.get_path_name(),'idle':idle.get_path_name() if idle else None,'walk':walk.get_path_name(),'run':run.get_path_name()}
spawner=unreal.load_asset(BASE+'/Blueprints/BP_MemoryAISpawner')
unreal.BlueprintEditorLibrary.compile_blueprint(spawner)
unreal.get_default_object(spawner.generated_class()).set_editor_property('one_shadow_per_room',True)
assert unreal.EditorAssetLibrary.save_loaded_asset(spawner)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
ES=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors=[a for a in ES.get_all_level_actors() if isinstance(a,unreal.MemoryAISpawner)]
assert actors,'No MemoryAI spawner in game map'
for actor in actors:actor.set_editor_property('one_shadow_per_room',True)
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ThirdPerson/Lvl_ThirdPerson')
report['logic_checks']=unreal.MemoryAISetup.run_logic_checks(world)
assert report['logic_checks'].startswith('PASS'),report['logic_checks']
json.dump(report,open(os.path.join(ROOT,'Saved/MemoryAI_ChickenZombie_install.json'),'w'),ensure_ascii=False,indent=2)
print('CHICKEN_ZOMBIE_INSTALLED',json.dumps(report),flush=True)
