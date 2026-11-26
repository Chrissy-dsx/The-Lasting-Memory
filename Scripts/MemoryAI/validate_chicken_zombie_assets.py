import unreal,os,json
ROOT=os.path.abspath(unreal.Paths.project_dir());BASE='/Game/WJYcomponent/MemoryAI'
report={'roles':{},'spawners':0}
for name,expected in [('BP_Tuanzi','SK_Chicken'),('BP_ForgettingShadow','SK_Zombie')]:
    bp=unreal.load_asset(BASE+'/Blueprints/'+name)
    cls=bp.generated_class();cdo=unreal.get_default_object(cls)
    visual=cdo.get_editor_property('spirit_visual')
    mesh=visual.get_editor_property('skeletal_mesh_asset')
    assert mesh and mesh.get_name()==expected,(name,mesh)
    move=cdo.get_editor_property('move_animation');fast=cdo.get_editor_property('fast_move_animation')
    assert move and fast,(name,'animation defaults missing')
    assert move.get_editor_property('skeleton')==mesh.get_editor_property('skeleton')
    report['roles'][name]={'mesh':mesh.get_path_name(),'move':move.get_path_name(),'fast':fast.get_path_name()}
spawner=unreal.load_asset(BASE+'/Blueprints/BP_MemoryAISpawner')
assert unreal.get_default_object(spawner.generated_class()).get_editor_property('one_shadow_per_room')
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if isinstance(actor,unreal.MemoryAISpawner):
        assert actor.get_editor_property('one_shadow_per_room');report['spawners']+=1
assert report['spawners']==1,report
report['perception_checks']=unreal.MemoryAISetup.run_logic_checks(world)
assert report['perception_checks'].startswith('PASS')
json.dump(report,open(os.path.join(ROOT,'Saved/MemoryAI_ChickenZombie_assets_validation.json'),'w'),ensure_ascii=False,indent=2)
print('CHICKEN_ZOMBIE_ASSETS_VALIDATED',json.dumps(report),flush=True)
