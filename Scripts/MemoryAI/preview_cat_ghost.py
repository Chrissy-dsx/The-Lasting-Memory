import unreal,os,time,traceback
state={'handle':None,'start':time.monotonic(),'stage':0}

def finish():
 if state['handle'] is not None:unreal.unregister_slate_post_tick_callback(state['handle']);state['handle']=None
 unreal.SystemLibrary.execute_console_command(unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')

def tick(dt):
 try:
  if state['stage']==0:
   world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world();editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
   origin=unreal.Vector(100000,100000,10000)
   floor=editor.spawn_actor_from_class(unreal.StaticMeshActor,origin+unreal.Vector(0,0,-6));floor.static_mesh_component.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'));floor.set_actor_scale3d(unreal.Vector(5,5,.1));floor.set_actor_location(origin+unreal.Vector(0,0,-6),False,False);preview_actors=[floor]
   for path,offset in [('/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_Tuanzi',unreal.Vector(-80,0,0)),('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow',unreal.Vector(90,0,0))]:
    cls=unreal.EditorAssetLibrary.load_blueprint_class(path);actor=editor.spawn_actor_from_class(cls,origin+offset);actor.set_actor_location(origin+offset,False,False);preview_actors.append(actor)
    visual=actor.get_editor_property('spirit_visual');mesh=visual.get_skeletal_mesh_asset();b=mesh.get_bounds();scale=actor.get_editor_property('visual_height')/(2*b.box_extent.z)
    visual.set_relative_scale3d(unreal.Vector(scale,scale,scale));visual.set_relative_location(unreal.Vector(0,0,-(b.origin.z-b.box_extent.z)*scale+5),False,False)
    visual.override_animation_data(actor.get_editor_property('idle_animation'),True,False,0,1)
    if isinstance(actor,unreal.ForgettingShadow):actor.get_editor_property('ghost_eyes').set_static_mesh(actor.get_editor_property('eyes_mesh'));actor.get_editor_property('ghost_eyes').set_visibility(True)
   for position,intensity in [(unreal.Vector(150,-200,280),60000),(unreal.Vector(-180,120,230),35000)]:
    light=editor.spawn_actor_from_class(unreal.PointLight,origin+position);light.point_light_component.set_editor_property('intensity',intensity);light.point_light_component.set_editor_property('attenuation_radius',1500)
   location=origin+unreal.Vector(320,-500,210);rotation=unreal.MathLibrary.find_look_at_rotation(location,origin+unreal.Vector(15,0,80))
   camera=editor.spawn_actor_from_class(unreal.SceneCapture2D,location,rotation);camera.set_actor_location(location,False,False);camera.set_actor_rotation(rotation,False);capture=camera.get_component_by_class(unreal.SceneCaptureComponent2D)
   rt=unreal.RenderingLibrary.create_render_target2d(world,1200,900,unreal.TextureRenderTargetFormat.RTF_RGBA8)
   settings=capture.get_editor_property('post_process_settings');settings.set_editor_property('override_auto_exposure_method',True);settings.set_editor_property('auto_exposure_method',unreal.AutoExposureMethod.AEM_MANUAL);settings.set_editor_property('override_auto_exposure_bias',True);settings.set_editor_property('auto_exposure_bias',-8);settings.set_editor_property('override_auto_exposure_apply_physical_camera_exposure',True);settings.set_editor_property('auto_exposure_apply_physical_camera_exposure',False);capture.set_editor_property('post_process_settings',settings);capture.set_editor_property('post_process_blend_weight',1);capture.set_editor_property('texture_target',rt);capture.set_editor_property('capture_source',unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR);capture.set_editor_property('fov_angle',38)
   state.update(stage=1,world=world,capture=capture,rt=rt,clock=time.monotonic());return
  if state['stage']==1 and time.monotonic()-state['clock']>12:
   state['capture'].capture_scene();state['stage']=2;state['clock']=time.monotonic();return
  if state['stage']==2 and time.monotonic()-state['clock']>2:
   unreal.RenderingLibrary.export_render_target(state['world'],state['rt'],os.path.abspath(unreal.Paths.project_saved_dir()),'MemoryRoles_preview.png')
   print('MEMORY_ROLES_PREVIEW_SAVED',flush=True);finish();state['stage']=3
  if time.monotonic()-state['start']>140:raise RuntimeError('Preview timed out')
 except Exception:traceback.print_exc();finish();state['stage']=3
state['handle']=unreal.register_slate_post_tick_callback(tick)
print('MEMORY_ROLES_PREVIEW_STARTED',flush=True)


