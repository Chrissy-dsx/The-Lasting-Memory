import unreal,json,os
base='/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING'
mesh=unreal.load_asset(base+'/SM/SM_Eyes');bp=unreal.load_asset(base+'/BP/BP_Ghost_Character')
result={'eye_bounds':str(mesh.get_bounds()),'templates':[]}
for c in bp.generated_class().get_editor_property('component_templates'):
 if isinstance(c,unreal.StaticMeshComponent):
  result['templates'].append({'name':c.get_name(),'mesh':str(c.get_editor_property('static_mesh')),'location':str(c.get_editor_property('relative_location')),'rotation':str(c.get_editor_property('relative_rotation')),'scale':str(c.get_editor_property('relative_scale3d')),'socket':str(c.get_editor_property('attach_socket_name'))})
json.dump(result,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryGhost_eye_templates.json'),'w'),indent=2)
print('MEMORY_GHOST_EYE_TEMPLATES',json.dumps(result),flush=True)
