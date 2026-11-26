"""Audit or repair collision for placed scene models and dungeon-room blueprints."""
from pathlib import Path
import json, os, shutil, re
import unreal as u

lib=u.EditorAssetLibrary
ss=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
editor=u.get_editor_subsystem(u.EditorActorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
stage=Path(u.Paths.project_saved_dir()).resolve()/'RoomCollision'
stage.mkdir(parents=True,exist_ok=True)
pawn=u.CollisionChannel.ECC_PAWN
query_modes=(u.CollisionEnabled.QUERY_ONLY,u.CollisionEnabled.QUERY_AND_PHYSICS)
apply=os.getenv('PCG1_APPLY_MODEL_COLLISION')=='1'
plants_only=os.getenv('PCG1_SOFT_PLANTS_ONLY')=='1'
geom={}
def mesh_of(c):return c.get_editor_property('static_mesh')
def shape(m):
 key=m.get_path_name()
 if key not in geom:
  body=m.get_editor_property('body_setup')
  if not body:geom[key]=[0,None]
  else:
   agg=body.get_editor_property('agg_geom')
   geom[key]=[sum(len(agg.get_editor_property(f)) for f in ('sphere_elems','box_elems','sphyl_elems','convex_elems')),str(body.get_editor_property('collision_trace_flag'))]
 return geom[key]
def audit(actor):
 result=[]
 for c in actor.get_components_by_class(u.StaticMeshComponent):
  m=mesh_of(c)
  if not m:continue
  b=m.get_bounds().box_extent;sc=c.get_world_scale()
  result.append({'name':c.get_name(),'mesh':m.get_path_name(),'extents':[round(abs(v*s),2) for v,s in [(b.x,sc.x),(b.y,sc.y),(b.z,sc.z)]],'visible':c.is_visible() and not c.get_editor_property('hidden_in_game'),'collision':str(c.get_collision_enabled()),'blocks_pawn':'BLOCK' in str(c.get_collision_response_to_channel(pawn)).upper(),'geometry':shape(m),'mobility':str(c.get_editor_property('mobility'))})
 return result
def blocks(c):
 return c.get_collision_enabled() in query_modes and 'BLOCK' in str(c.get_collision_response_to_channel(pawn)).upper()

def is_effect(name, mesh):
 # Confetti sheets and floor-length water surfaces represent effects, not solid objects.
 key=(name+' '+mesh).lower()
 return any(word in key for word in ('confetti','water_surface','watersurface','poolwater','fx_plane'))

def is_soft_plant(mesh):
 # Use the asset name, since components can have generic names such as Sphere.
 leaf=mesh.rsplit('.',1)[-1].lower()
 return leaf.startswith(('grass_medium_02_', 'flower_empodium_', 'flower_ursinia_',
                         'flower_gazania_', 'dandelion_01_', 'celandine_01_',
                         'sm_grasscard', 'sm_flowercard'))

def requires_block(data):
 return data['visible'] and not is_soft_plant(data['mesh']) and not is_effect(data['name'],data['mesh'])

def plant_needs_update(data):
 return is_soft_plant(data['mesh']) and 'NO_COLLISION' not in data['collision']

def set_soft_plant(c):
 c.modify()
 c.set_collision_profile_name('NoCollision',False)
 c.set_editor_property('can_ever_affect_navigation',False)
 assert c.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION,c.get_name()

def set_block(c,data):
 movable='MOVABLE' in data['mobility'].upper()
 c.modify()
 c.set_collision_profile_name('BlockAllDynamic' if movable else 'BlockAll',False)
 # Tiny details do not need a second nav-mesh obstacle on top of their furniture.
 if min(data['extents'])<16 and max(data['extents'])<150:
  c.set_editor_property('can_ever_affect_navigation',False)
 assert blocks(c),c.get_name()

def patch_blueprint(bp, actor_rows):
 by_name={i['name']:i for i in actor_rows if plant_needs_update(i) or (not plants_only and requires_block(i) and ('NO_COLLISION' in i['collision'] or not i['blocks_pawn']))}
 if not by_name:return 0
 seen=set()
 for h in ss.k2_gather_subobject_data_for_blueprint(bp):
  d=ss.k2_find_subobject_data_from_handle(h)
  name=str(sl.get_variable_name(d))
  if name in seen or name not in by_name:continue
  c=sl.get_object_for_blueprint(d,bp)
  if not isinstance(c,u.StaticMeshComponent):continue
  if is_soft_plant(by_name[name]['mesh']):set_soft_plant(c)
  else:set_block(c,by_name[name])
  seen.add(name)
 assert set(by_name)==seen,(bp.get_name(),sorted(set(by_name)-seen)[:20])
 return len(seen)

def ensure_mesh(m):
 ct,flag=shape(m)
 if ct or 'COMPLEX_AS_SIMPLE' in str(flag):return False
 assert m.get_path_name().startswith('/Game/'),m
 body=m.get_editor_property('body_setup')
 assert body,m
 body.modify()
 body.set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
 geom.pop(m.get_path_name(),None)
 assert lib.save_loaded_asset(m,False)
 return True

def test_sweeps(actor):
 if not re.fullmatch(r'roomWJY(?:4|[5-9]|1[0-2])',actor.get_class().get_name().removesuffix('_C')):return {}
 v=u.Vector;o=actor.get_actor_location()
 def sweep(a,b,r=28,h=62):
  hit=u.SystemLibrary.capsule_trace_single_by_profile(actor,o+v(*a),o+v(*b),r,h,'Pawn',False,[],u.DrawDebugTrace.NONE,ignore_self=False)
  return hit is not None
 # The source room's local bounds are X=0..1920, Y=-920..1000.
 # Four openings use the original entrance centerline and each actual exit arrow.
 z=117
 doors={
  'entrance':sweep((-160,0,z),(220,0,z)),
  'east':sweep((1700,0,z),(2080,0,z)),
  'north':sweep((980,790,z),(980,1150,z)),
  'south':sweep((975,-1080,z),(975,-690,z)),
 }
 solid={'wall':sweep((-160,600,z),(225,600,z)),
        'floor':sweep((960,40,230),(960,40,75))}
 return {'doors_blocked':doors,'solids_blocked':solid}

main=u.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
assert main
report={'map':{},'rooms':{},'changed':{},'sweeps':{}}
map_changed=0
for a in editor.get_all_level_actors():
 data=audit(a)
 if not data:continue
 report['map'][a.get_path_name()]=data
 if apply:
  by_name={i['name']:i for i in data if plant_needs_update(i) or (not plants_only and requires_block(i))}
  for c in a.get_components_by_class(u.StaticMeshComponent):
   i=by_name.get(c.get_name())
   if not i:continue
   if is_soft_plant(i['mesh']):
    set_soft_plant(c);map_changed+=1;continue
   ensure_mesh(mesh_of(c))
   if not blocks(c):set_block(c,i);map_changed+=1
if map_changed:
 assert u.EditorLoadingAndSavingUtils.save_map(main,'/Game/ThirdPerson/Lvl_ThirdPerson')

assets=[]
for p in lib.list_assets('/Game/PROCEEDDURALDUNGEON',False,False):
 bp=lib.load_asset(p)
 if not isinstance(bp,u.Blueprint) or bp.get_name().startswith('GENERATER'):continue
 assets.append((p,bp))
# Parent components must be processed before their room variants.
def rank(pair):
 n=pair[1].get_name()
 return (0 if n=='MASTER-ROOM' else 1 if n.startswith('memory-ROOM') else 2,n)
for p,bp in sorted(assets,key=rank):
 cls=lib.load_blueprint_class(p)
 a=editor.spawn_actor_from_class(cls,u.Vector(100000,100000,10000))
 assert a,p
 before=audit(a)
 checks_before=test_sweeps(a)
 if apply and not plants_only:
  for c in a.get_components_by_class(u.StaticMeshComponent):
   m=mesh_of(c)
   if m and c.is_visible() and not c.get_editor_property('hidden_in_game') and not is_soft_plant(m.get_path_name()) and not is_effect(c.get_name(),m.get_path_name()):ensure_mesh(m)
 editor.destroy_actor(a)
 if apply:
  updated=patch_blueprint(bp,before)
  if updated:
   u.BlueprintEditorLibrary.compile_blueprint(bp)
   assert lib.save_loaded_asset(bp,False),p
  a=editor.spawn_actor_from_class(lib.load_blueprint_class(p),u.Vector(100000,100000,10000))
  assert a
  after=audit(a)
  checks_after=test_sweeps(a)
  editor.destroy_actor(a)
  if plants_only:
   assert {i['name']:i for i in before if not is_soft_plant(i['mesh'])}=={i['name']:i for i in after if not is_soft_plant(i['mesh'])},p
  invalid=[i for i in after if plant_needs_update(i) or (requires_block(i) and (not i['blocks_pawn'] or 'NO_COLLISION' in i['collision'] or (not i['geometry'][0] and 'COMPLEX_AS_SIMPLE' not in str(i['geometry'][1]))))]
  assert not invalid,(p,invalid[:8])
  if checks_after and checks_before:
   assert not any(hit and not checks_before['doors_blocked'][k] for k,hit in checks_after['doors_blocked'].items()),(p,checks_before,checks_after)
  report['rooms'][p]=after
  report['changed'][p]=updated
  report['sweeps'][p]={'before':checks_before,'after':checks_after}
  print('ROOM_COLLISION_SAVED',bp.get_name(),updated,checks_after,flush=True)
 else:
  report['rooms'][p]=before
  report['sweeps'][p]=checks_before
report['map_changed']=map_changed
(stage/('soft_plants.json' if apply and plants_only else 'applied.json' if apply else 'audit.json')).write_text(json.dumps(report,indent=2),encoding='utf8')
print('ROOM_COLLISION_DONE',apply,len(report['map']),len(report['rooms']),sum(report['changed'].values()),flush=True)

