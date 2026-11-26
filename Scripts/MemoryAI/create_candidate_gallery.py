import unreal,os,json
ROOT=os.path.abspath(unreal.Paths.project_dir());BASE='/Game/WJYcomponent/MemoryAI'
report=json.load(open(os.path.join(ROOT,'Saved/RoomGenerationFix_import_report.json'),encoding='utf-8'))
LEVEL=BASE+'/Maps/L_MemoryAI_ModelGallery'
LES=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem);ES=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
assert LES.new_level(LEVEL)
cube=unreal.load_asset('/Engine/BasicShapes/Cube')
floor=ES.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(1125,675,-10))
floor.static_mesh_component.set_static_mesh(cube);floor.set_actor_scale3d(unreal.Vector(32,24,.1));floor.set_actor_label('Gallery_Floor')
for i,entry in enumerate(report['imports']):
    x=(i%6)*450;y=(i//6)*450
    mesh=unreal.load_asset(entry['mesh'])
    actor=ES.spawn_actor_from_class(unreal.SkeletalMeshActor,unreal.Vector(x,y,20))
    actor.set_actor_label('Model_'+entry['name'])
    component=actor.skeletal_mesh_component;component.set_skeletal_mesh_asset(mesh)
    origin,extent=actor.get_actor_bounds(False)
    scale=150/max(1,extent.z*2)
    actor.set_actor_scale3d(unreal.Vector(scale,scale,scale))
    actor.set_actor_location(unreal.Vector(x,y,25-(origin.z-20-extent.z)*scale),False,False)
    anims=entry['animations']
    if anims:
        anim=next((a for a in anims if 'idle' in a.lower()),anims[0])
        component.override_animation_data(unreal.load_asset(anim),True,True,0,1)
    tile=ES.spawn_actor_from_class(unreal.StaticMeshActor,unreal.Vector(x,y,5))
    tile.static_mesh_component.set_static_mesh(cube);tile.set_actor_scale3d(unreal.Vector(3.6,3.6,.1));tile.set_actor_label('Tile_'+entry['name'])
    label=ES.spawn_actor_from_class(unreal.TextRenderActor,unreal.Vector(x-120,y-185,45),unreal.Rotator(0,-90,0))
    label.set_actor_label('Label_'+entry['name'])
    text=label.get_component_by_class(unreal.TextRenderComponent)
    text.set_text(unreal.Text(entry['name']));text.set_world_size(27);text.set_text_render_color(unreal.Color(30,45,65,255))
sun=ES.spawn_actor_from_class(unreal.DirectionalLight,unreal.Vector(0,0,800),unreal.Rotator(-55,-35,0))
sun.light_component.set_editor_property('intensity',6.0)
sky=ES.spawn_actor_from_class(unreal.SkyLight,unreal.Vector(1000,700,500))
sky.light_component.set_editor_property('intensity',1.5)
atmosphere=ES.spawn_actor_from_class(unreal.SkyAtmosphere,unreal.Vector(0,0,-1000))
camera=ES.spawn_actor_from_class(unreal.CameraActor,unreal.Vector(1125,-1800,2000))
camera.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(camera.get_actor_location(),unreal.Vector(1125,675,50)),False)
unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
assert LES.save_current_level()
print('CANDIDATE_GALLERY_CREATED',LEVEL,len(report['imports']),flush=True)
