"""Author roomWJY5–12 from the roomWJY4 blueprint, preserving its shell and connectors."""
import unreal as u
from pathlib import Path
import json, math, sys, hashlib, os
sys.path.insert(0,str(Path(__file__).resolve().parent))
REFINED=bool(os.getenv('WJY_REFINED'))
if REFINED:
 from wjy_youth_refined import ROOMS as YOUTH
 from wjy_modern_refined import ROOMS as MODERN
 from wjy_refined_materials import room_finishes
else:
 from wjy_youth_layouts import ROOMS as YOUTH
 from wjy_modern_layouts import ROOMS as MODERN

ROOMS={**YOUTH,**MODERN}
lib=u.EditorAssetLibrary
at=u.AssetToolsHelpers.get_asset_tools()
mel=u.MaterialEditingLibrary
ss=u.get_engine_subsystem(u.SubobjectDataSubsystem)
sl=u.SubobjectDataBlueprintFunctionLibrary
sub=u.get_editor_subsystem(u.EditorActorSubsystem)
stage=Path(u.Paths.project_saved_dir()).resolve()/'WJYNewRooms'
base='/Game/WJYcomponent/GrandmaLifeRooms'
target='/Game/PROCEEDDURALDUNGEON'
template=target+'/roomWJY4'
real_file=Path(u.Paths.project_content_dir()).resolve()/'PROCEEDDURALDUNGEON/roomWJY4.uasset'
original_hash=hashlib.sha256(real_file.read_bytes()).hexdigest()
assets=json.loads((stage/'imported_meshes.json').read_text(encoding='utf8'))
if REFINED:
 for alias,key in {
  'refined_tv':'flat_screen_tv_55','refined_bed':'nest_160_storage_bed','refined_smartphone':'smartphone_61_detailed',
  'refined_rice_cooker':'rice_cooker_detailed','refined_fridge':'freestanding_fridge_freezer_600',
  'refined_sink':'kitchen_sink_base_600','refined_laptop':'modern_laptop_textured','refined_sewing':'old_sewing_machine',
  'wooden_table_03':'woodentable_03','camera_01':'camera_01',
 }.items():assets[alias]=assets[key]
vec=u.Vector
cube=lib.load_asset('/Engine/BasicShapes/Cube.Cube')
floor_z=51.4
# Leave the generator pool alone. Only the new child-layout assets are written.

def mat(n, role, color, tex=False):
 name=f'M_Room{n:02}_{role}'
 folder=base+'/Finishes'
 path=folder+'/'+name
 result=lib.load_asset(path) if lib.does_asset_exist(path) else None
 if result:return result
 result=at.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
 assert result
 if tex:
  tname=f'T_Room{n}_{role}'
  tpath=folder+'/'+tname
  if not lib.does_asset_exist(tpath):
   t=u.AssetImportTask();t.filename=str(stage/'finishes'/(tname+'.png'));t.destination_path=folder;t.automated=True;t.save=True
   at.import_asset_tasks([t])
  tx=lib.load_asset(tpath);assert tx,tpath
  expr=mel.create_material_expression(result,u.MaterialExpressionTextureSample,-350,0)
  expr.set_editor_property('texture',tx)
  assert mel.connect_material_property(expr,'RGB',u.MaterialProperty.MP_BASE_COLOR)
 else:
  expr=mel.create_material_expression(result,u.MaterialExpressionConstant3Vector,-350,0)
  expr.set_editor_property('constant',u.LinearColor(*color,1.0))
  assert mel.connect_material_property(expr,'',u.MaterialProperty.MP_BASE_COLOR)
 rough=mel.create_material_expression(result,u.MaterialExpressionConstant,-350,200)
 rough.set_editor_property('r',.71 if role=='Floor' and n>=9 else .88)
 assert mel.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
 mel.recompile_material(result)
 assert lib.save_loaded_asset(result)
 return result

def scan(bp):
 handles=ss.k2_gather_subobject_data_for_blueprint(bp)
 results={}
 for h in handles:
  d=ss.k2_find_subobject_data_from_handle(h)
  name=str(sl.get_variable_name(d))
  if name not in results:results[name]=(h,d)
 return handles[0],results

def component(d,bp):
 return sl.get_object_for_blueprint(d,bp) or sl.get_object(d)

def add_component(bp,parent,cls,name):
 p=u.AddNewSubobjectParams(parent_handle=parent,new_class=cls,blueprint_context=bp,skip_mark_blueprint_modified=True)
 h,fail=ss.add_new_subobject(p)
 assert not str(fail),(name,str(fail))
 assert ss.rename_subobject(h,name),name
 c=component(ss.k2_find_subobject_data_from_handle(h),bp)
 assert c,name
 return h,c

def place(bp,root,name,mesh,xyz,scale,yaw,material=None,collides=True,pitch=0,roll=0):
 _,c=add_component(bp,root,u.StaticMeshComponent,name)
 c.set_static_mesh(mesh)
 c.set_editor_property('relative_location',vec(*xyz))
 c.set_editor_property('relative_rotation',u.Rotator(pitch=pitch,yaw=yaw,roll=roll))
 c.set_editor_property('relative_scale3d',vec(*scale))
 c.set_collision_profile_name('BlockAll' if collides else 'NoCollision',False)
 if material:c.set_material(0,material)
 return c

def meshes_for(layout):
 out=[]
 for p in layout['props']:
  key=p[0]
  path=assets[key[1:]] if key.startswith('@') else key
  mesh=lib.load_asset(path)
  assert isinstance(mesh,u.StaticMesh),(key,path)
  out.append((p,mesh))
 return out

def prop_geometry(p,mesh):
 key,nx,ny,z,size,yaw=p
 b=mesh.get_bounds();ex=b.box_extent;origin=b.origin
 roll=-90 if key=='@refined_smartphone' else 0
 pitch=0
 # Allow native proportions for appliances and furniture. The phone is
 # authored upright, so turn it flat before measuring the supported bounds.
 flat=u.Transform(rotation=u.Rotator(pitch=pitch,roll=roll))
 corners=[origin+vec(x*ex.x,y*ex.y,z*ex.z) for x in (-1,1) for y in (-1,1) for z in (-1,1)]
 flat_corners=[u.MathLibrary.transform_location(flat,c) for c in corners]
 plan=max(max(getattr(c,k) for c in flat_corners)-min(getattr(c,k) for c in flat_corners) for k in ('x','y'))
 scale=size/plan if size else 1.
 rotation=u.Transform(rotation=u.Rotator(pitch=pitch,roll=roll,yaw=yaw))
 moved=[u.MathLibrary.transform_location(rotation,c)*scale for c in corners]
 low=[min(getattr(c,k) for c in moved) for k in ('x','y','z')]
 high=[max(getattr(c,k) for c in moved) for k in ('x','y','z')]
 px=115+1690*nx;py=-805+1690*ny
 rx=(high[0]-low[0])/2;ry=(high[1]-low[1])/2
 assert px-rx>=101 and px+rx<=1819 and py-ry>=-819 and py+ry<=899,(key,nx,ny,rx,ry)
 return {'p':p,'mesh':mesh,'px':px,'py':py,'z':z,'scale':scale,'dx':(high[0]+low[0])/2,'dy':(high[1]+low[1])/2,'dz':low[2],'rx':rx,'ry':ry,'h':high[2]-low[2],'pitch':pitch,'roll':roll}

def structural(actor):
 rows={}
 for c in actor.get_components_by_class(u.SceneComponent):
  name=c.get_name()
  if name.startswith(('WJY4_','Grandma','LifeProp','LifeRug','LifePanel')):continue
  if isinstance(c,(u.ArrowComponent,u.BoxComponent,u.StaticMeshComponent)) or name=='DefaultSceneRoot':
   if isinstance(c,u.StaticMeshComponent):
    m=c.get_editor_property('static_mesh');mp=m.get_path_name() if m else None
   else:mp=None
   l=c.get_world_location();r=c.get_world_rotation();s=c.get_world_scale()
   rows[name]=([round(a,4) for a in [l.x,l.y,l.z,r.pitch,r.yaw,r.roll,s.x,s.y,s.z]],mp)
   if isinstance(c,u.BoxComponent):
    e=c.get_unscaled_box_extent();rows[name]+=((e.x,e.y,e.z),)
 return rows

def spawn(path):
 a=sub.spawn_actor_from_class(lib.load_blueprint_class(path),vec(0,0,0))
 assert a,path
 return a

source_actor=spawn(template)
expected=structural(source_actor)
sub.destroy_actor(source_actor)
report={}
all_plans={n:[prop_geometry(p,m) for p,m in meshes_for(layout)] for n,layout in ROOMS.items()}
for n,layout in sorted(ROOMS.items()):
 plans=all_plans[n]
 path=f'{target}/roomWJY{n}'
 bp=lib.load_asset(path) if lib.does_asset_exist(path) else lib.duplicate_asset(template,path)
 assert bp
 ctx,existing=scan(bp)
 remove=[h for name,(h,d) in existing.items() if name.startswith(('WJY4_','Grandma','LifeProp','LifeRug','LifePanel')) and sl.can_delete(d)]
 if remove:
  removed=ss.delete_subobjects(ctx,remove,bp)
  assert removed==len(remove),(n,removed,len(remove))
 ctx,entries=scan(bp)
 assert 'DefaultSceneRoot' in entries
 root=entries['DefaultSceneRoot'][0]
 wall,floor,accent=layout['palette']
 mats=room_finishes(n) if REFINED else {role:mat(n,role,col,tex) for role,col,tex in [('Walls',wall,False),('Floor',floor,True),('Accent',accent,False),('Rug',accent,True)]}
 recolored=0
 for name,(h,d) in entries.items():
  if name.startswith('WJY2_Finish_Floor'):
   component(d,bp).set_material(0,mats['Floor']);recolored+=1
  elif name.startswith('WJY3_') and ('Glass' not in name):
   c=component(d,bp)
   if isinstance(c,u.StaticMeshComponent):
    role='Accent' if any(k in name for k in ('Skirt','Trim','Wood','Door','Sill','Mullion','Sash','WindowFrame')) else 'Walls'
    c.set_material(0,mats[role]);recolored+=1
 assert recolored>=60,(n,recolored)
 group,_=add_component(bp,root,u.SceneComponent,'GrandmaLifeLayout')
 rugs={
  5:[(.27,.25,420,340),(.71,.75,285,220)],6:[(.73,.25,340,280)],7:[(.29,.73,420,315),(.72,.23,330,250)],
  8:[(.28,.26,450,360),(.73,.76,360,280)],9:[(.33,.25,385,390),(.71,.27,355,300)],
  10:[(.30,.277,390,370)],11:[(.27,.716,460,420),(.71,.26,320,280)],12:[(.704,.30,345,280),(.282,.72,385,305)]}
 if REFINED:
  rugs={5:[(.26,.73,380,300),(.72,.22,370,280)],6:[(.72,.25,360,320)],7:[(.29,.74,380,300),(.73,.24,360,280)],8:[(.26,.27,385,320),(.74,.76,420,340)],9:[(.275,.197,455,495),(.81,.246,465,350),(.25,.79,350,275)],10:[(.299,.265,410,365)],11:[(.265,.88,475,340),(.73,.24,400,300)],12:[(.72,.25,405,365),(.27,.76,405,350)]}
 for i,(nx,ny,w,d) in enumerate(rugs[n]):
  place(bp,group,f'LifeRug_{i:02}',cube,(115+nx*1690,-805+ny*1690,floor_z+.2),(w/100,d/100,.011),0,mats['Rug'])
 for i,g in enumerate(plans):
  key,*_,yaw=g['p'];x,y,z=g['px'],g['py'],g['z'];h=g['h'];sx=g['scale']
  # Small tabletop items can snap to furniture where their authored height is close.
  if z>=30:
   tops=[]
   for other in plans:
    if other is g or other['z']!=0 or other['rx']<18 or other['ry']<16:continue
    if abs(x-other['px'])>other['rx']-2 or abs(y-other['py'])>other['ry']-2:continue
    surface=other['h']
    if other['p'][0]=='@kitchen_counter':surface=90*other['scale']
    if other['p'][0]=='@sewing_table':surface=68*other['scale']
    if abs(surface-z)<=19:tops.append(surface)
   if tops:z=min(tops,key=lambda t:abs(t-z))+.5
  name=g['mesh'].get_name().replace('-','_')[:34]
  place(bp,group,f'LifeProp_{i:02}_{name}',g['mesh'],(x-g['dx'],y-g['dy'],floor_z+z-g['dz']),(sx,sx,sx),yaw,pitch=g['pitch'],roll=g['roll'])
 u.BlueprintEditorLibrary.compile_blueprint(bp)
 a=spawn(path)
 actual=structural(a)
 assert actual==expected,(n,sorted(set(actual)^set(expected)),[(k,actual[k],v) for k,v in expected.items() if k in actual and actual[k]!=v][:4])
 scene=a.get_components_by_class(u.SceneComponent)
 prop_count=sum(c.get_name().startswith('LifeProp_') for c in scene)
 remaining=[c.get_name() for c in scene if c.get_name().startswith('WJY4_')]
 assert prop_count==len(plans) and not remaining,(n,prop_count,remaining)
 sub.destroy_actor(a)
 assert lib.save_loaded_asset(bp,False)
 report[n]={'asset':path,'theme':layout['title'],'props':prop_count,'structure_components_equal':len(expected),'room_size_cm':[1920,1920],
            'layout':[{'model':g['mesh'].get_path_name(),'location':[round(g['px'],1),round(g['py'],1),g['z']],'half_size':[round(g['rx'],1),round(g['ry'],1)]} for g in plans]}
 print('WJY_ROOM_DONE',n,prop_count,len(expected),flush=True)
 (stage/('rooms_refined_report.json' if REFINED else 'rooms_build_report.json')).write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
assert hashlib.sha256(real_file.read_bytes()).hexdigest()==original_hash
print('WJY_NEW_ROOMS_DONE',len(report),flush=True)

