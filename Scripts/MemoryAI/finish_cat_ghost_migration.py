import unreal,os,json,traceback
BASE='/Game/WJYcomponent/MemoryAI';CAT=BASE+'/DANGO/Content/AnimX';SHADOW=BASE+'/SHADOW_OF_FORGETTING'
try:
 reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
 opts=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False)
 world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
 old_paths=[]
 for folder,name in [('Blueprints','BP_Tuanzi'),('Blueprints','BP_ForgettingShadow'),('Blueprints','BP_MemoryAISpawner'),('PCG','PCG_RoomMemoryPopulation')]:
  p=BASE+'/'+folder+'/'+name
  disk=os.path.join(unreal.Paths.project_content_dir(),p[len('/Game/'):]+'.uasset')
  if os.path.isfile(disk):old_paths.append(p+'.'+name)
 report={'redirectors':'Package redirects enabled; runtime packages are resaved at final locations','roles':{},'textures':{}}
 seeds=[BASE+'/DANGO/Blueprints/BP_Tuanzi',BASE+'/DANGO/Blueprints/BP_MemoryAISpawner',BASE+'/DANGO/PCG/PCG_RoomMemoryPopulation',SHADOW+'/Blueprints/BP_ForgettingShadow']
 for role,path,expected in [('cat',seeds[0],CAT+'/Cats/Realistic/Mesh/SK_Cat_R'),('ghost',seeds[3],SHADOW+'/SKM/SKM_Ghost')]:
  bp=unreal.load_asset(path);assert bp,path
  cdo=unreal.get_default_object(bp.generated_class());visual=cdo.get_editor_property('spirit_visual');mesh=visual.get_skeletal_mesh_asset()
  assert mesh==unreal.load_asset(expected),(role,str(mesh))
  anims=[cdo.get_editor_property(p) for p in ['idle_animation','move_animation','fast_move_animation']]
  assert all(a and a.get_editor_property('skeleton')==mesh.get_editor_property('skeleton') for a in anims)
  report['roles'][role]={'blueprint':path,'mesh':mesh.get_path_name(),'animations':[a.get_path_name() for a in anims]}
 for mat_name,param,texture in [('MI_Cat_Body_ANX','Body.color','Body/T_Cat_body_White'),('MI_Cat_Fur_ANX','Fur.color','Fur/T_Cat_fur_White'),('MI_Cat_R_Eye_ANX','Iris_color','Eyes/T_Cat_eye_White')]:
  mat=unreal.load_asset(CAT+'/Cats/Realistic/Materials/'+mat_name);tex=unreal.load_asset(CAT+'/Cats/Realistic/Textures/'+texture)
  assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat,param)==tex,param
  report['textures'][param]=tex.get_path_name();seeds.extend([mat.get_path_name().split('.')[0],tex.get_path_name().split('.')[0]])
 def remap(p):
  for old,new in [('/Game/AnimX/',CAT+'/'),('/Game/GhostsInTheDark/',SHADOW+'/'),('/Game/Splash/',BASE+'/DANGO/Content/Splash/')]:
   if p.startswith(old):return new+p[len(old):]
  return p
 queue=list(seeds);seen=set();saved=[]
 while queue:
  path=remap(queue.pop()).split('.')[0]
  if path in seen:continue
  seen.add(path)
  if not path.startswith((BASE+'/DANGO/',SHADOW+'/')):continue
  for dep in reg.get_dependencies(path,opts):queue.append(str(dep))
  obj=unreal.load_asset(path)
  if obj:
   assert unreal.EditorAssetLibrary.save_loaded_asset(obj,False),path
   saved.append(path)
 report['resaved_dependencies']=saved
 assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ThirdPerson/Lvl_ThirdPerson')
 assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
 reg.search_all_assets(True)
 old_prefixes=[BASE+'/'+f+'/' for f in ['Blueprints','Maps','Materials','Models','PCG','SourceModels','Textures']]
 def doomed(p):return any(p.startswith(prefix) for prefix in old_prefixes)
 blockers=[]
 for prefix in old_prefixes:
  for asset in reg.get_assets_by_path(prefix.rstrip('/'),recursive=True):
   package=str(asset.package_name)
   external=[str(x) for x in reg.get_referencers(package,opts) if not doomed(str(x))]
   if external:blockers.append({'asset':package,'referencers':external})
 report['cleanup_blockers']=blockers
 report['logic_checks']=unreal.MemoryAISetup.run_logic_checks(world)
 assert report['logic_checks'].startswith('PASS'),report['logic_checks']
 json.dump(report,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryRoles_install.json'),'w'),indent=2)
 # A fresh-process audit follows before any deletion.
 print('MEMORY_ROLES_INSTALLED',json.dumps({k:v for k,v in report.items() if k!='resaved_dependencies'}),flush=True)
except Exception:traceback.print_exc();raise
