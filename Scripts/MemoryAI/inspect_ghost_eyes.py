import unreal,os,json
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/BP/BP_Ghost_Character')
actor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls,unreal.Vector(100000,100000,10000))
result=[]
for c in actor.get_components_by_class(unreal.StaticMeshComponent):
 mesh=c.get_editor_property('static_mesh')
 result.append({'name':c.get_name(),'mesh':mesh.get_path_name() if mesh else None,'location':str(c.get_editor_property('relative_location')),'rotation':str(c.get_editor_property('relative_rotation')),'scale':str(c.get_editor_property('relative_scale3d')),'socket':str(c.get_editor_property('attach_socket_name')),'parent':str(c.get_editor_property('attach_parent')),'materials':[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]})
json.dump(result,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryGhost_eyes_inspect.json'),'w'),indent=2)
print('MEMORY_GHOST_EYES_INSPECTED',json.dumps(result),flush=True)
actor.destroy_actor()
