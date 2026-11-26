import unreal,os,json,time,traceback
root=os.path.abspath(unreal.Paths.project_dir())
state={'phase':'start','runs':[],'started':time.monotonic(),'last':0,'handle':None}
def stop_callback():
    if state['handle'] is not None:unreal.unregister_slate_post_tick_callback(state['handle']);state['handle']=None
def tick(dt):
    try:
        world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
        if state['phase']=='start':
            unreal.EditorLevelLibrary.editor_play_simulate();state['phase']='running';state['last']=time.monotonic();return
        if state['phase']=='running' and world and unreal.SystemLibrary.get_game_time_in_seconds(world)>=9:
            actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.Actor)
            rooms=[a for a in actors if a.actor_has_tag('MemoryPlannedRoom')]
            items=[a for a in actors if isinstance(a,unreal.MemoryFragment) and not a.get_editor_property('collected')]
            positions=sorted([[round(a.get_actor_location().x,1),round(a.get_actor_location().y,1),round(a.get_actor_location().z,1)] for a in items])
            age=[a.get_game_time_since_creation() for a in rooms]
            assert len(rooms)==11 and len(items)>=40,(len(rooms),len(items))
            triggers=[a.get_editor_property('pickup_trigger') for a in items]
            assert all(t.get_collision_enabled()==unreal.CollisionEnabled.QUERY_ONLY and t.get_editor_property('generate_overlap_events') for t in triggers)
            pickup=unreal.MemoryItemsSetup.run_checks(world)
            assert pickup.startswith('PASS'),pickup
            result={'rooms':len(rooms),'stars':len(items),'all_pickup_triggers_enabled':True,'pickup_checks':pickup,'generation_span':max(age)-min(age),'geometry':unreal.MemoryAISetup.validate_generated_rooms(world),'positions':positions}
            assert result['generation_span']>=.8 and 'overlap_pairs=0' in result['geometry'],result
            state['runs'].append(result);print('MEMORY_ITEMS_SIE_ROUND',len(state['runs']),json.dumps({k:v for k,v in result.items() if k!='positions'}),flush=True)
            unreal.EditorLevelLibrary.editor_end_play();state['phase']='stopping';state['last']=time.monotonic();return
        if state['phase']=='stopping' and not world and time.monotonic()-state['last']>2:
            if len(state['runs'])<2:state['phase']='start';return
            report={'passed':True,'runs':state['runs'],'random_positions_changed':state['runs'][0]['positions']!=state['runs'][1]['positions']}
            assert report['random_positions_changed']
            json.dump(report,open(os.path.join(root,'Saved/MemoryItems_SIE_validation.json'),'w'),indent=2)
            print('MEMORY_ITEMS_SIE_VALIDATED',flush=True);stop_callback()
            unreal.EditorAssetLibrary.sync_browser_to_objects(['/Game/WJYcomponent/MemoryItems/BP_MemoryFragment','/Game/WJYcomponent/MemoryItems/SM_MemoryStar'])
        if time.monotonic()-state['started']>180:raise RuntimeError('SIE validation timed out')
    except Exception:
        traceback.print_exc();stop_callback()
        if unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world():unreal.EditorLevelLibrary.editor_end_play()
state['handle']=unreal.register_slate_post_tick_callback(tick)
print('MEMORY_ITEMS_SIE_VALIDATION_STARTED',flush=True)

