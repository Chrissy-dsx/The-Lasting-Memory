import unreal,os,time,json,traceback
root=os.path.abspath(unreal.Paths.project_dir());state={'phase':0,'started':time.monotonic(),'runs':[],'handle':None}

def finish():
    if state['handle'] is not None:unreal.unregister_slate_post_tick_callback(state['handle']);state['handle']=None
    subsystem=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    if subsystem.get_game_world():unreal.EditorLevelLibrary.editor_end_play()
    unreal.SystemLibrary.execute_console_command(subsystem.get_editor_world(),'QUIT_EDITOR')

def inspect(world):
    rooms=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryRoomPCG)
    stars=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryFragment)
    shadows=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ForgettingShadow)
    spawner=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryAISpawner)[0]
    assert len(rooms)==11,(len(rooms),len(stars),len(shadows))
    assert all(r.get_editor_property('graph_completions')==1 and not r.get_editor_property('sampling_failed') for r in rooms)
    assert len(shadows)==11,len(shadows)
    targets=sum(r.get_editor_property('target_stars') for r in rooms)
    assert spawner.get_editor_property('memory_fragments_generated')==targets
    for r in rooms:
        room=r.get_editor_property('source_room')
        rs=[s for s in stars if s.get_editor_property('source_room')==room]
        assert 4<=r.get_editor_property('target_stars')<=7
        assert len(rs)==r.get_editor_property('target_stars'),(room.get_name(),len(rs),r.get_editor_property('target_stars'))
        assert sum(s.get_editor_property('assigned_room')==room for s in shadows)==1
    for s in stars:
        assert s.actor_has_tag('MemoryPCGGenerated') and s.get_attach_parent_actor() is None
        assert not s.get_editor_property('collected')
        trigger=s.get_editor_property('pickup_trigger')
        assert trigger.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY and trigger.get_editor_property('generate_overlap_events'),s.get_name()
        mesh=s.get_editor_property('item_mesh')
        defaults=unreal.get_default_object(s.get_class()).get_editor_property('item_mesh')
        assert abs(mesh.get_editor_property('relative_rotation').roll-90)<.1
        assert mesh.get_material(0)==defaults.get_material(0)
        assert (s.get_actor_scale3d()-unreal.Vector(1,1,1)).length()<.001
    assert all(s.actor_has_tag('MemoryPCGGenerated') for s in shadows)
    geometry=unreal.MemoryAISetup.validate_generated_rooms(world)
    assert 'overlap_pairs=0' in geometry,geometry
    pickup=unreal.MemoryItemsSetup.run_checks(world)
    assert pickup.startswith('PASS'),pickup
    result={'rooms':len(rooms),'pcg_graphs_completed':len(rooms),'shadows':len(shadows),'stars':len(stars),'all_pickup_triggers_enabled':True,'pickup_checks':pickup,'geometry':geometry,'positions':sorted([[round(s.get_actor_location().x),round(s.get_actor_location().y),round(s.get_actor_location().z)] for s in stars])}
    return result,rooms,stars,shadows,spawner

def tick(dt):
    try:
        subsystem=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem);world=subsystem.get_game_world()
        if state['phase']==0:
            unreal.EditorLevelLibrary.editor_play_simulate();state['phase']=1;return
        if state['phase']==1 and world:
            clock=unreal.SystemLibrary.get_game_time_in_seconds(world)
            if clock<12:return
            rooms=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryRoomPCG)
            if len(rooms)!=11 or not all(r.get_editor_property('graph_completions')==1 for r in rooms):
                if clock>55:raise AssertionError([(r.get_name(),r.get_editor_property('graph_completions'),r.get_editor_property('sampling_failed')) for r in rooms])
                return
            result,rooms,stars,shadows,spawner=inspect(world)
            state['runs'].append(result);state['count']=spawner.get_editor_property('memory_fragments_generated')
            state['clock']=clock;state['sample']=stars[0];state['yaw']=stars[0].get_actor_rotation().yaw
            stars[-1].destroy_actor();state['phase']=2;return
        if state['phase']==2 and world and unreal.SystemLibrary.get_game_time_in_seconds(world)-state['clock']>=2:
            spawner=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryAISpawner)[0]
            stars=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryFragment)
            assert spawner.get_editor_property('memory_fragments_generated')==state['count']
            assert len(stars)==state['runs'][-1]['stars']-1
            assert abs((state['sample'].get_actor_rotation().yaw-state['yaw'])%360-120)<8
            # Delete one room during simulation. Only its PCG outputs should retire.
            population=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryRoomPCG)[-1]
            source=population.get_editor_property('source_room');state['removed_room']=source
            state['remaining_stars']=sum(s.get_editor_property('source_room')!=source for s in stars)
            source.destroy_actor();state['clock']=unreal.SystemLibrary.get_game_time_in_seconds(world);state['phase']=3;return
        if state['phase']==3 and world and unreal.SystemLibrary.get_game_time_in_seconds(world)-state['clock']>=2:
            assert len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryRoomPCG))==10
            assert len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.ForgettingShadow))==10
            assert len(unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryFragment))==state['remaining_stars']
            state['runs'][-1].update(no_star_respawn=True,rotation_preserved=True,room_cleanup_passed=True)
            print('MEMORY_PCG_SIE_ROUND',len(state['runs']),json.dumps({k:v for k,v in state['runs'][-1].items() if k!='positions'}),flush=True)
            unreal.EditorLevelLibrary.editor_end_play();state['phase']=4;state['stopped']=time.monotonic();return
        if state['phase']==4 and not world and time.monotonic()-state['stopped']>2:
            if len(state['runs'])<2:state['phase']=0;return
            assert state['runs'][0]['positions']!=state['runs'][1]['positions']
            report={'passed':True,'positions_changed':True,'runs':state['runs']}
            json.dump(report,open(os.path.join(root,'Saved/MemoryPCG_SIE_validation.json'),'w'),indent=2)
            print('MEMORY_PCG_SIE_VALIDATED',flush=True);finish();state['phase']=5
        if time.monotonic()-state['started']>220:raise RuntimeError('PCG SIE test timed out')
    except Exception:
        traceback.print_exc();finish();state['phase']=5
state['handle']=unreal.register_slate_post_tick_callback(tick)
print('MEMORY_PCG_SIE_CHECK_STARTED',flush=True)


