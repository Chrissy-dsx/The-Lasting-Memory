import unreal,os,time,json,traceback
root=os.path.abspath(unreal.Paths.project_dir());state={'phase':0,'handle':None,'started':time.monotonic()}
def finish():
    unreal.unregister_slate_post_tick_callback(state['handle'])
    if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world():unreal.EditorLevelLibrary.editor_end_play()
    if '-StarRotationCheckAutoQuit' in unreal.SystemLibrary.get_command_line():
        unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')
def tick(dt):
    try:
        if time.monotonic()-state['started']>120:raise RuntimeError('Rotation check timed out')
        if state['phase']==0:unreal.EditorLevelLibrary.editor_play_simulate();state['phase']=1;return
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if not world:return
        clock=unreal.SystemLibrary.get_game_time_in_seconds(world)
        if state['phase']==1 and clock>=6:
            items=[a for a in unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryFragment) if not a.get_editor_property('collected')]
            if len(items)<2:return
            state['items']=items[:2];state['before']=[(a.get_actor_rotation().yaw,a.get_actor_location()) for a in state['items']];state['clock']=clock;state['phase']=2
        if state['phase']==2 and clock-state['clock']>=1.5:
            result=[]
            for item,(yaw,location) in zip(state['items'],state['before']):
                turned=(item.get_actor_rotation().yaw-yaw)%360;expected=60*(clock-state['clock'])%360
                assert abs((turned-expected+180)%360-180)<3,(turned,expected)
                assert (item.get_actor_location()-location).length()<.1
                comp=item.get_editor_property('item_mesh');bounds=comp.get_editor_property('static_mesh').get_bounds();t=comp.get_world_transform()
                dimensions=[bounds.box_extent.x,bounds.box_extent.y,bounds.box_extent.z];thin=dimensions.index(min(dimensions));axis=[unreal.Vector(1,0,0),unreal.Vector(0,1,0),unreal.Vector(0,0,1)][thin]
                normal=unreal.MathLibrary.transform_direction(t,axis);assert abs(normal.z)<.01,normal
                points=[unreal.MathLibrary.transform_location(t,bounds.origin+unreal.Vector(x*bounds.box_extent.x,y*bounds.box_extent.y,z*bounds.box_extent.z)) for x in [-1,1] for y in [-1,1] for z in [-1,1]]
                bottom=min(p.z for p in points);assert abs(bottom-item.get_actor_location().z)<.1,(bottom,item.get_actor_location())
                result.append({'star':item.get_name(),'turned_degrees':turned,'expected_degrees':expected,'upright':True,'position_unchanged':True,'mesh_bottom_at_actor_ground':True})
            json.dump({'passed':True,'checks':result},open(os.path.join(root,'Saved/MemoryStar_rotation_validation.json'),'w'),indent=2)
            print('ROTATING_STARS_VALIDATED',json.dumps(result),flush=True);finish();state['phase']=3
    except Exception:traceback.print_exc();finish();state['phase']=3
state['handle']=unreal.register_slate_post_tick_callback(tick)
print('ROTATING_STARS_CHECK_STARTED',flush=True)
