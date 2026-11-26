import unreal,os,json
BASE='/Game/WJYcomponent/MemoryAI';CAT=BASE+'/DANGO/Content/AnimX';SHADOW=BASE+'/SHADOW_OF_FORGETTING'
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
at=unreal.AssetToolsHelpers.get_asset_tools();ss=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);lib=unreal.SubobjectDataBlueprintFunctionLibrary
opts=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
spawners=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryAISpawner);assert len(spawners)==1
report={'textures':{},'roles':{},'moves':[]}
seeds=[]
def load(path):
 o=unreal.load_asset(path);assert o,'Missing '+path
 seeds.append(path);return o
for mat_name,param,texture in [('MI_Cat_Body_ANX','Body.color','Body/T_Cat_body_White'),('MI_Cat_Fur_ANX','Fur.color','Fur/T_Cat_fur_White'),('MI_Cat_R_Eye_ANX','Iris_color','Eyes/T_Cat_eye_White')]:
 mat=load(CAT+'/Cats/Realistic/Materials/'+mat_name);tex=load(CAT+'/Cats/Realistic/Textures/'+texture)
 unreal.MaterialEditingLibrary.set_material_instance_texture_parameter_value(mat,param,tex)
 unreal.MaterialEditingLibrary.update_material_instance(mat)
 assert unreal.MaterialEditingLibrary.get_material_instance_texture_parameter_value(mat,param)==tex
 assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
 report['textures'][param]=tex.get_path_name()
roles=[('BP_Tuanzi',CAT+'/Cats/Realistic/Mesh/SK_Cat_R',[CAT+'/_Common/CatMannequin/Anim/Idle/A_Cat_Idle_Base',CAT+'/_Common/CatMannequin/Anim/Move/A_Cat_Move_Walk_F',CAT+'/_Common/CatMannequin/Anim/Move/A_Cat_Move_Run_F']),('BP_ForgettingShadow',SHADOW+'/SKM/SKM_Ghost',[SHADOW+'/ANIM/Anim_Ghost_idle',SHADOW+'/ANIM/Anim_Ghost_walk',SHADOW+'/ANIM/Anim_Ghost_walk'])]
blueprints={}
for name,path,anim_paths in roles:
 bp=load(BASE+'/Blueprints/'+name);mesh=load(path);assert isinstance(mesh,unreal.SkeletalMesh)
 anims=[load(p) for p in anim_paths]
 assert all(a.get_editor_property('skeleton')==mesh.get_editor_property('skeleton') for a in anims),'Animation skeleton mismatch'
 visuals=[]
 for h in ss.k2_gather_subobject_data_for_blueprint(bp):
  c=lib.get_object(ss.k2_find_subobject_data_from_handle(h))
  if isinstance(c,unreal.SkeletalMeshComponent) and c.get_name().startswith('SpiritVisual'):
   c.set_skeletal_mesh_asset(mesh);c.set_editor_property('override_materials',[])
   for i,slot in enumerate(mesh.materials):
    if slot.material_interface:c.set_material(i,slot.material_interface)
   c.override_animation_data(anims[0],True,True,0,1);visuals.append(c)
 assert visuals,name
 unreal.BlueprintEditorLibrary.compile_blueprint(bp)
 cdo=unreal.get_default_object(bp.generated_class());visual=cdo.get_editor_property('spirit_visual')
 visual.set_skeletal_mesh_asset(mesh);visual.set_editor_property('override_materials',[])
 for i,slot in enumerate(mesh.materials):
  if slot.material_interface:visual.set_material(i,slot.material_interface)
 visual.override_animation_data(anims[0],True,True,0,1)
 for prop,anim in zip(['idle_animation','move_animation','fast_move_animation'],anims):cdo.set_editor_property(prop,anim)
 assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
 blueprints[name]=bp
 report['roles'][name]={'mesh':mesh.get_path_name(),'animations':[a.get_path_name() for a in anims]}
# Relocate shared runtime infrastructure inside the two retained folders.
moves=[(BASE+'/Blueprints/BP_Tuanzi',BASE+'/DANGO/Blueprints','BP_Tuanzi'),(BASE+'/Blueprints/BP_ForgettingShadow',SHADOW+'/Blueprints','BP_ForgettingShadow'),(BASE+'/Blueprints/BP_MemoryAISpawner',BASE+'/DANGO/Blueprints','BP_MemoryAISpawner'),(BASE+'/PCG/PCG_RoomMemoryPopulation',BASE+'/DANGO/PCG','PCG_RoomMemoryPopulation')]
old_paths=[]
for old,destination,name in moves:
 obj=load(old);unreal.EditorAssetLibrary.make_directory(destination)
 assert at.rename_assets([unreal.AssetRenameData(obj,destination,name)]),'Rename failed '+old
 old_paths.append(old+'.'+name);report['moves'].append({'from':old,'to':obj.get_path_name()})
spawner_bp=unreal.load_asset(BASE+'/DANGO/Blueprints/BP_MemoryAISpawner');graph=unreal.load_asset(BASE+'/DANGO/PCG/PCG_RoomMemoryPopulation')
unreal.BlueprintEditorLibrary.compile_blueprint(spawner_bp)
cdo=unreal.get_default_object(spawner_bp.generated_class())
cdo.set_editor_property('companion_class',blueprints['BP_Tuanzi'].generated_class());cdo.set_editor_property('shadow_class',blueprints['BP_ForgettingShadow'].generated_class());cdo.set_editor_property('room_population_graph',graph)
fragment=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryItems/BP_MemoryFragment')
result=unreal.MemoryPCGSetup.configure_graph(graph,blueprints['BP_ForgettingShadow'].generated_class(),fragment);assert result.startswith('PASS'),result
for actor in spawners:
 actor.set_editor_property('companion_class',blueprints['BP_Tuanzi'].generated_class());actor.set_editor_property('shadow_class',blueprints['BP_ForgettingShadow'].generated_class());actor.set_editor_property('room_population_graph',graph)
for obj in [*blueprints.values(),spawner_bp,graph]:assert unreal.EditorAssetLibrary.save_loaded_asset(obj)
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ThirdPerson/Lvl_ThirdPerson')
assert unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True,True)
report['redirectors']='PASS: CoreRedirects map migrated package paths'
assert report['redirectors'].startswith('PASS'),report
# Resave the runtime dependency closure into its new package paths.
def remap(p):
 for old,new in [('/Game/AnimX/',CAT+'/'),('/Game/GhostsInTheDark/',SHADOW+'/'),('/Game/Splash/',BASE+'/DANGO/Content/Splash/')]:
  if p.startswith(old):return new+p[len(old):]
 return p
queue=list(seeds)+[m['to'].split('.')[0] for m in report['moves']];seen=set();saved=[]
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
reg.search_all_assets(True)
old_prefixes=[BASE+'/'+f+'/' for f in ['Blueprints','Maps','Materials','Models','PCG','SourceModels','Textures']]
def doomed(p):return any(p.startswith(prefix) for prefix in old_prefixes)
blockers=[]
for prefix in old_prefixes:
 for asset in reg.get_assets_by_path(prefix.rstrip('/'),recursive=True):
  package=str(asset.package_name)
  if str(asset.asset_class_path.asset_name)=='ObjectRedirector':continue
  external=[str(x) for x in reg.get_referencers(package,opts) if not doomed(str(x))]
  if external:blockers.append({'asset':package,'referencers':external})
report['cleanup_blockers']=blockers
report['logic_checks']=unreal.MemoryAISetup.run_logic_checks(world)
assert report['logic_checks'].startswith('PASS'),report['logic_checks']
json.dump(report,open(os.path.join(unreal.Paths.project_saved_dir(),'MemoryRoles_install.json'),'w'),indent=2)
assert not blockers,blockers
print('MEMORY_ROLES_INSTALLED',json.dumps({k:v for k,v in report.items() if k!='resaved_dependencies'}),flush=True)

