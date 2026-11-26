import unreal,time,json,os,traceback
state={'handle':None,'phase':0,'start':time.monotonic()}
def tick(dt):
 try:
  subsystem=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
  if state['phase']==0:unreal.EditorLevelLibrary.editor_play_simulate();state['phase']=1;return
  world=subsystem.get_game_world()
  if world and unreal.SystemLibrary.get_game_time_in_seconds(world)>8:
   actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ForgettingShadow)
   if len(actors)<11:return
   data=[]
   for a in actors:
    component=a.get_editor_property('ghost_eyes');configured=a.get_editor_property('eyes_mesh');actual=component.get_editor_property('static_mesh')
    data.append({'actor':a.get_name(),'configured':str(configured),'actual':str(actual),'socket':str(component.get_attach_socket_name()),'visible':component.is_visible()})
   json.dump(data,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryGhost_eyes_final.json'),'w'),indent=2)
   assert all(d['configured']!='None' and d['configured']==d['actual'] and d['socket']=='eyes' and d['visible'] for d in data),data
   print('MEMORY_GHOST_EYES_RUNTIME_VALIDATED',len(data),flush=True)
   unreal.unregister_slate_post_tick_callback(state['handle']);unreal.EditorLevelLibrary.editor_end_play();unreal.SystemLibrary.execute_console_command(subsystem.get_editor_world(),'QUIT_EDITOR');state['phase']=2
  if time.monotonic()-state['start']>80:raise RuntimeError('Eyes validation timed out')
 except Exception:
  traceback.print_exc();unreal.unregister_slate_post_tick_callback(state['handle']);unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')
state['handle']=unreal.register_slate_post_tick_callback(tick)

