import unreal,json,os
base='/Game/WJYcomponent/MemoryAI'
cat=base+'/DANGO/Content/AnimX';ghost=base+'/SHADOW_OF_FORGETTING'
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
report={}
for path in [cat+'/Cats/Realistic/Mesh/SK_Cat_R',ghost+'/SKM/SKM_Ghost']:
 mesh=unreal.load_asset(path);assert isinstance(mesh,unreal.SkeletalMesh),path
 report[path]={'skeleton':str(mesh.get_editor_property('skeleton')),'bounds':str(mesh.get_bounds()),'materials':[{'slot':str(x.material_slot_name),'material':x.material_interface.get_path_name() if x.material_interface else None} for x in mesh.materials]}
for path in [cat+'/Cats/Realistic/Materials/MI_Cat_Body_ANX',cat+'/Cats/Realistic/Materials/MI_Cat_Fur_ANX',cat+'/Cats/Realistic/Materials/MI_Cat_R_Eye_ANX',ghost+'/MAT/INST/MI_Ghost']:
 mat=unreal.load_asset(path);assert mat,path
 report[path]={'parent':str(mat.get_editor_property('parent')),'textures':[{'name':str(x.parameter_info.name),'value':str(x.parameter_value)} for x in mat.get_editor_property('texture_parameter_values')],'scalars':[{'name':str(x.parameter_info.name),'value':x.parameter_value} for x in mat.get_editor_property('scalar_parameter_values')]}
bp=unreal.load_asset(ghost+'/BP/BP_Ghost_Character')
if bp:
 ss=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);lib=unreal.SubobjectDataBlueprintFunctionLibrary;components=[]
 for h in ss.k2_gather_subobject_data_for_blueprint(bp):
  c=lib.get_object(ss.k2_find_subobject_data_from_handle(h))
  if isinstance(c,unreal.SceneComponent):
   v={'name':c.get_name(),'class':c.get_class().get_name(),'location':str(c.get_editor_property('relative_location')),'rotation':str(c.get_editor_property('relative_rotation'))}
   if isinstance(c,unreal.StaticMeshComponent):v['mesh']=str(c.get_editor_property('static_mesh'))
   components.append(v)
 report['ghost_components']=components
old=base+'/Blueprints/BP_Tuanzi'; opts=unreal.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True,include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False)
for path in [old,base+'/Blueprints/BP_ForgettingShadow',base+'/Blueprints/BP_MemoryAISpawner',base+'/PCG/PCG_RoomMemoryPopulation']:
 report[path]={'referencers':[str(x) for x in reg.get_referencers(path,opts)]}
out=os.path.join(unreal.Paths.project_saved_dir(),'MemoryRoles_inspect.json');json.dump(report,open(out,'w'),indent=2)
print('MEMORY_ROLES_INSPECTED',json.dumps(report),flush=True)
