import unreal as u
import os,time,traceback
refined=bool(os.getenv('WJY_REFINED'))
stage=os.path.abspath(os.path.join(u.Paths.project_saved_dir(),'WJYNewRooms','RefinedPreview' if refined else 'Preview'))
os.makedirs(stage,exist_ok=True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
s={'step':0,'time':time.monotonic(),'captures':[]}
def finish():
 u.unregister_slate_post_tick_callback(s['handle'])
 u.SystemLibrary.execute_console_command(u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world(),'QUIT_EDITOR')
def tick(dt):
 try:
  if s['step']==0:
   world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
   assert world
   sub=u.get_editor_subsystem(u.EditorActorSubsystem)
   sun=sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(100000,100000,1500),u.Rotator(pitch=-57,yaw=28))
   sun.get_component_by_class(u.DirectionalLightComponent).set_editor_property('intensity',5.5)
   fill=sub.spawn_actor_from_class(u.DirectionalLight,u.Vector(100000,100000,1500),u.Rotator(pitch=-44,yaw=204))
   fl=fill.get_component_by_class(u.DirectionalLightComponent)
   fl.set_editor_property('intensity',2.4);fl.set_editor_property('cast_shadows',False)
   for n in range(5,13):
    origin=u.Vector(100000+((n-5)%4)*4800,100000+((n-5)//4)*4800,10000)
    if refined:
     for px,py in [(430,-430),(1440,-430),(430,490),(1440,490)]:
      li=sub.spawn_actor_from_class(u.PointLight,origin+u.Vector(px,py,570))
      lc=li.get_component_by_class(u.PointLightComponent)
      lc.set_editor_property('use_inverse_squared_falloff',False)
      lc.set_editor_property('light_falloff_exponent',2.)
      lc.set_editor_property('intensity',3.2)
      lc.set_editor_property('attenuation_radius',1250.)
      lc.set_editor_property('cast_shadows',False)
    cls=u.EditorAssetLibrary.load_blueprint_class(f'/Game/PROCEEDDURALDUNGEON/roomWJY{n}')
    a=sub.spawn_actor_from_class(cls,origin);a.set_actor_location(origin,False,False)
    shots=[(str(n),origin+u.Vector(960,40,100),u.Vector(-460,-630,3100),2960.)]
    if refined:
     focus={5:(.29,.74),6:(.74,.27),7:(.25,.74),8:(.75,.80),9:(.275,.20),10:(.70,.92),11:(.265,.87),12:(.74,.20)}
     x,y=focus[n]
     az=1 if y<.5 else -1
     shots.append((str(n)+'_Detail',origin+u.Vector(115+x*1690,-805+y*1690,110),u.Vector(380,az*525,390),1000.))
    for name,target,offset,width in shots:
     loc=target+offset;r=u.MathLibrary.find_look_at_rotation(loc,target)
     ca=sub.spawn_actor_from_class(u.SceneCapture2D,loc,r);ca.set_actor_location(loc,False,False);ca.set_actor_rotation(r,False)
     c=ca.get_component_by_class(u.SceneCaptureComponent2D)
     rt=u.RenderingLibrary.create_render_target2d(world,1120,900,u.TextureRenderTargetFormat.RTF_RGBA8)
     for k,v in [('texture_target',rt),('capture_source',u.SceneCaptureSource.SCS_FINAL_COLOR_LDR),('capture_every_frame',False),('capture_on_movement',False),('projection_type',u.CameraProjectionMode.ORTHOGRAPHIC),('ortho_width',width)]:c.set_editor_property(k,v)
     pp=c.get_editor_property('post_process_settings')
     for k,v in [('override_auto_exposure_method',True),('auto_exposure_method',u.AutoExposureMethod.AEM_MANUAL),('override_auto_exposure_apply_physical_camera_exposure',True),('auto_exposure_apply_physical_camera_exposure',False),('override_auto_exposure_bias',True),('auto_exposure_bias',.25)]:pp.set_editor_property(k,v)
     c.set_editor_property('post_process_settings',pp);c.set_editor_property('post_process_blend_weight',1)
     s['captures'].append((name,c,rt))
   print('WJY_PREVIEW_SETUP',len(s['captures']),flush=True)
   s.update(step=1,time=time.monotonic(),world=world)
  elif s['step']==1 and time.monotonic()-s['time']>12:
   for _,c,_ in s['captures']:c.capture_scene()
   s.update(step=2,time=time.monotonic())
  elif s['step']==2 and time.monotonic()-s['time']>3:
   for n,_,rt in s['captures']:u.RenderingLibrary.export_render_target(s['world'],rt,stage,f'roomWJY{n}.png')
   print('WJY_PREVIEW_DONE',flush=True);finish()
 except Exception:
  traceback.print_exc();finish()
s['handle']=u.register_slate_post_tick_callback(tick)





