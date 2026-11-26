import unreal, os, json, shutil

base='/Game/WJYcomponent/MemoryAI'
paths=[base+'/DANGO/Blueprints/BP_Tuanzi',base+'/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow']
backup=os.path.join(unreal.Paths.project_saved_dir(),'NPCGroundContactBackup')
os.makedirs(backup,exist_ok=True)
for path in paths:
    src=os.path.join(unreal.Paths.project_content_dir(),path.removeprefix('/Game/')+'.uasset')
    dst=os.path.join(backup,os.path.basename(src))
    if not os.path.exists(dst):shutil.copy2(src,dst)

cat=unreal.load_asset(paths[0]);unreal.BlueprintEditorLibrary.compile_blueprint(cat)
cdo=unreal.get_default_object(cat.generated_class())
for prop in ['hover_offset','hover_amplitude','hover_frequency']:cdo.set_editor_property(prop,0.0)
anim=base+'/DANGO/Content/AnimX/_Common/CatMannequin/Anim/'
report={}
for prop,path in [('idle_animation','Idle/A_Cat_Idle_Base'),('move_animation','Move/A_Cat_Move_Walk_F'),('fast_move_animation','Move/A_Cat_Move_Run_F')]:
    asset=unreal.load_asset(anim+path);assert asset
    assert asset.get_editor_property('skeleton')==cdo.get_editor_property('spirit_visual').get_skeletal_mesh_asset().get_editor_property('skeleton')
    cdo.set_editor_property(prop,asset);report[prop]=asset.get_path_name()
visual=cdo.get_editor_property('spirit_visual')
visual.override_animation_data(cdo.get_editor_property('idle_animation'),True,True,0,1)
visual.set_editor_property('visibility_based_anim_tick_option',unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
assert unreal.EditorAssetLibrary.save_loaded_asset(cat,False)

ghost=unreal.load_asset(paths[1]);unreal.BlueprintEditorLibrary.compile_blueprint(ghost)
smoke=unreal.load_asset(base+'/SHADOW_OF_FORGETTING/FX/NS_Smoke');assert isinstance(smoke,unreal.NiagaraSystem)
unreal.get_default_object(ghost.generated_class()).set_editor_property('disappear_smoke',smoke)
assert unreal.EditorAssetLibrary.save_loaded_asset(ghost,False)
report.update(hover_offset=0,hover_amplitude=0,smoke=smoke.get_path_name())
with open(os.path.join(unreal.Paths.project_saved_dir(),'NPCGroundContact_install.json'),'w') as f:json.dump(report,f,indent=2)
print('NPC_GROUND_CONTACT_INSTALLED '+json.dumps(report),flush=True)
