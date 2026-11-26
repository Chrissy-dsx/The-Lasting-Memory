import unreal,json,os
base='/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING'
bp=unreal.load_asset(base+'/Blueprints/BP_ForgettingShadow');eye=unreal.load_asset(base+'/SM/SM_Eyes')
cdo=unreal.get_default_object(bp.generated_class());mesh=cdo.get_editor_property('spirit_visual').get_skeletal_mesh_asset()
anims={p:cdo.get_editor_property(p) for p in ['idle_animation','move_animation','fast_move_animation']}
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo=unreal.get_default_object(bp.generated_class());cdo.set_editor_property('eyes_mesh',eye)
cdo.get_editor_property('spirit_visual').set_skeletal_mesh_asset(mesh)
for p,a in anims.items():cdo.set_editor_property(p,a)
cdo.get_editor_property('ghost_eyes').set_static_mesh(eye)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp,False)
assert unreal.EditorAssetLibrary.save_loaded_asset(eye,False)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
actor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(bp.generated_class(),unreal.Vector(5000,5000,1000))
eyes=actor.get_editor_property('ghost_eyes')
assert eyes.get_editor_property('static_mesh')==eye
assert str(eyes.get_editor_property('attach_socket_name'))=='eyes'
assert eyes.is_visible()
print('MEMORY_GHOST_EYES_INSTALLED',eye.get_path_name(),str(eyes.get_editor_property('attach_socket_name')),flush=True)
actor.destroy_actor()
