import unreal,os,json
BASE='/Game/WJYcomponent/MemoryAI';CAT=BASE+'/DANGO/Content/AnimX';SHADOW=BASE+'/SHADOW_OF_FORGETTING'
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
opts=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False)
old_prefixes=[BASE+'/'+f+'/' for f in ['Blueprints','Maps','Materials','Models','PCG','SourceModels','Textures']]
def doomed(p):return any(p.startswith(prefix) for prefix in old_prefixes)
blockers=[]
for prefix in old_prefixes:
 for asset in reg.get_assets_by_path(prefix.rstrip('/'),recursive=True):
  package=str(asset.package_name)
  external=[str(x) for x in reg.get_referencers(package,opts) if not doomed(str(x))]
  if external:blockers.append({'asset':package,'referencers':external})
roles={}
for label,path,expected in [('cat',BASE+'/DANGO/Blueprints/BP_Tuanzi',CAT+'/Cats/Realistic/Mesh/SK_Cat_R'),('ghost',SHADOW+'/Blueprints/BP_ForgettingShadow',SHADOW+'/SKM/SKM_Ghost')]:
 bp=unreal.load_asset(path);assert bp
 cdo=unreal.get_default_object(bp.generated_class());mesh=cdo.get_editor_property('spirit_visual').get_skeletal_mesh_asset()
 assert mesh==unreal.load_asset(expected),(label,str(mesh))
 for prop in ['idle_animation','move_animation','fast_move_animation']:
  anim=cdo.get_editor_property(prop);assert anim and anim.get_editor_property('skeleton')==mesh.get_editor_property('skeleton'),(label,prop)
 roles[label]=mesh.get_path_name()
for mat_name,param,texture in [('MI_Cat_Body_ANX','Body.color','Body/T_Cat_body_White'),('MI_Cat_Fur_ANX','Fur.color','Fur/T_Cat_fur_White'),('MI_Cat_R_Eye_ANX','Iris_color','Eyes/T_Cat_eye_White')]:
 mat=unreal.load_asset(CAT+'/Cats/Realistic/Materials/'+mat_name);tex=unreal.load_asset(CAT+'/Cats/Realistic/Textures/'+texture)
 assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat,param)==tex
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryAISpawner);assert len(actors)==1
actor=actors[0]
graph=unreal.load_asset(BASE+'/DANGO/PCG/PCG_RoomMemoryPopulation');assert graph
for obj in [actor,unreal.get_default_object(actor.get_class())]:
 assert obj.get_editor_property('room_population_graph')==graph,str(obj)
 assert obj.get_editor_property('companion_class')==unreal.EditorAssetLibrary.load_blueprint_class(BASE+'/DANGO/Blueprints/BP_Tuanzi')
 assert obj.get_editor_property('shadow_class')==unreal.EditorAssetLibrary.load_blueprint_class(SHADOW+'/Blueprints/BP_ForgettingShadow')
report={'passed':not blockers,'cleanup_blockers':blockers,'roles':roles,'white_textures_verified':True,'spawner_and_pcg_verified':True}
json.dump(report,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryRoles_cleanup_audit.json'),'w'),indent=2)
assert not blockers,blockers
print('MEMORY_ROLES_CLEANUP_SAFE',json.dumps(report),flush=True)
