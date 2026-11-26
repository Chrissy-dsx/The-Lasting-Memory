import unreal,os,json,traceback
state={'phase':0,'handle':None}
def tick(dt):
 try:
  subsystem=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  if state['phase']==0:
   cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/BP/BP_Ghost_Character')
   unreal.get_editor_subsystem(unreal.EditorActorSubsystem).spawn_actor_from_class(cls,unreal.Vector(5000,0,500))
   unreal.EditorLevelLibrary.editor_play_simulate();state['phase']=1;return
  world=subsystem.get_game_world()
  if state['phase']==1 and world and unreal.SystemLibrary.get_game_time_in_seconds(world)>2:
   cls=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/BP/BP_Ghost_Character')
   actors=unreal.GameplayStatics.get_all_actors_of_class(world,cls);assert actors
   result=[]
   for c in actors[0].get_components_by_class(unreal.StaticMeshComponent):
    mesh=c.get_editor_property('static_mesh')
    def vector(name):
     v=c.get_editor_property(name);return [v.x,v.y,v.z]
    r=c.get_editor_property('relative_rotation')
    result.append({'name':c.get_name(),'mesh':mesh.get_path_name() if mesh else None,'location':vector('relative_location'),'rotation':[r.pitch,r.yaw,r.roll],'scale':vector('relative_scale3d'),'socket':str(c.get_editor_property('attach_socket_name')),'parent':str(c.get_editor_property('attach_parent')),'materials':[c.get_material(i).get_path_name() if c.get_material(i) else None for i in range(c.get_num_materials())]})
   json.dump(result,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryGhost_eyes_runtime.json'),'w'),indent=2)
   print('MEMORY_GHOST_EYES_RUNTIME',json.dumps(result),flush=True)
   unreal.unregister_slate_post_tick_callback(state['handle']);unreal.EditorLevelLibrary.editor_end_play();unreal.SystemLibrary.execute_console_command(subsystem.get_editor_world(),'QUIT_EDITOR');state['phase']=2
 except Exception:
  traceback.print_exc();unreal.unregister_slate_post_tick_callback(state['handle']);unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')
state['handle']=unreal.register_slate_post_tick_callback(tick)
