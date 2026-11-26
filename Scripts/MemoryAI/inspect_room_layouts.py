import unreal,os,json
root=os.path.abspath(unreal.Paths.project_dir());bp=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/GENERATER')
cdo=unreal.get_default_object(bp.generated_class())
classes=list(cdo.get_editor_property('room list'))
start=unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/roomFJH1')
if start not in classes:classes.append(start)
sub=unreal.get_editor_subsystem(unreal.EditorActorSubsystem);result=[]
for cls in classes:
    actor=sub.spawn_actor_from_class(cls,unreal.Vector(100000,100000,0))
    data={'class':cls.get_path_name(),'boxes':[],'arrows':[]}
    for c in actor.get_components_by_class(unreal.BoxComponent):
        if c.get_name().startswith('overlapbox'):data['boxes'].append({'name':c.get_name(),'center':str(c.get_world_location()-actor.get_actor_location()),'extent':str(c.get_unscaled_box_extent()),'transform':str(c.get_world_transform())})
    for c in actor.get_components_by_class(unreal.ArrowComponent):
        data['arrows'].append({'name':c.get_name(),'parent':c.get_attach_parent().get_name() if c.get_attach_parent() else None,'position':str(c.get_world_location()-actor.get_actor_location()),'rotation':str(c.get_world_rotation())})
    result.append(data);sub.destroy_actor(actor)
json.dump(result,open(os.path.join(root,'Saved/RoomPlanner_templates.json'),'w'),indent=2)
print('ROOM_TEMPLATES_INSPECTED',len(result))
