import unreal,json,os
bp=unreal.load_asset('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow')
visual=unreal.get_default_object(bp.generated_class()).get_editor_property('spirit_visual')
mesh=unreal.load_asset('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/SM/SM_Eyes')
result={'bounds':str(mesh.get_bounds()),'sockets':[str(n) for n in visual.get_all_socket_names()],'eyes_exists':visual.does_socket_exist('eyes')}
json.dump(result,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryGhost_eye_attachment.json'),'w'),indent=2)
print('MEMORY_GHOST_EYE_ATTACHMENT',json.dumps(result),flush=True)
