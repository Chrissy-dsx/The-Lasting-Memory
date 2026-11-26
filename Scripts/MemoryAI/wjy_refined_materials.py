"""Detailed PBR finishes for the eight refined life rooms."""
from pathlib import Path
import json
import unreal as u

BASE='/Game/WJYcomponent/GrandmaLifeRooms/Refined/Surfaces'
STAGE=Path(u.Paths.project_saved_dir()).resolve()/'WJYNewRooms'
LIB=u.EditorAssetLibrary
AT=u.AssetToolsHelpers.get_asset_tools()
MEL=u.MaterialEditingLibrary
MANIFEST=json.loads((STAGE/'refined_surfaces'/'manifest.json').read_text(encoding='utf8'))
FLOORS={5:('old_wooden_floor_02',6),6:('floor_tiles_06',6),7:('old_wooden_floor_02',7),8:('diagonal_parquet',6),9:('wood_floor',5),10:('interior_tiles',7),11:('wood_floor',6),12:('diagonal_parquet',6)}
WALL_COLORS={5:(.66,.55,.40),6:(.63,.67,.54),7:(.68,.57,.53),8:(.53,.66,.68),9:(.81,.83,.73),10:(.89,.87,.77),11:(.71,.79,.83),12:(.79,.73,.79)}
TRIMS={5:(.22,.13,.065),6:(.28,.32,.24),7:(.31,.17,.12),8:(.30,.22,.13),9:(.65,.68,.60),10:(.48,.54,.52),11:(.57,.62,.65),12:(.49,.38,.29)}

def texture(slug,channel):
 p=MANIFEST[slug][channel];name=f'T_{slug}_{channel}';folder=BASE+'/Textures'
 asset=f'{folder}/{name}'
 t=LIB.load_asset(asset) if LIB.does_asset_exist(asset) else None
 if t:return t
 import shutil
 copy=STAGE/'refined_surfaces'/(name+Path(p).suffix)
 shutil.copyfile(p,copy)
 task=u.AssetImportTask();task.filename=str(copy);task.destination_path=folder;task.automated=True;task.save=False
 AT.import_asset_tasks([task])
 t=task.get_objects()[0]
 if channel=='nor_dx':t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
 else:t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_DEFAULT)
 t.set_editor_property('srgb',channel=='diff')
 assert LIB.save_loaded_asset(t)
 return t

def set_pin(a,out,b,inp=''):
 assert MEL.connect_material_expressions(a,out,b,inp),(out,inp)
def wire(expr,out,prop):
 assert MEL.connect_material_property(expr,out,prop),str(prop)

def pbr(n,role,color,source,tiling,pattern=False):
 name=f'M_Life{n:02}_{role}_PBR';path=BASE+'/'+name
 if LIB.does_asset_exist(path):return LIB.load_asset(path)
 m=AT.create_asset(name,BASE,u.Material,u.MaterialFactoryNew())
 def e(cls,x,y):return MEL.create_material_expression(m,cls,x,y)
 uv=e(u.MaterialExpressionTextureCoordinate,-800,60);uv.set_editor_property('u_tiling',float(tiling));uv.set_editor_property('v_tiling',float(tiling))
 def sample(t,typ,y,coords=True):
  s=e(u.MaterialExpressionTextureSample,-570,y)
  s.set_editor_property('texture',t);s.set_editor_property('sampler_type',typ)
  if coords:set_pin(uv,'',s)
  return s
 if pattern:
  pname=f'T_Room{n}_Rug';pattern_tex=LIB.load_asset('/Game/WJYcomponent/GrandmaLifeRooms/Finishes/'+pname)
  b=sample(pattern_tex,u.MaterialSamplerType.SAMPLERTYPE_COLOR,-140,False)
  grain=sample(texture(source,'diff'),u.MaterialSamplerType.SAMPLERTYPE_COLOR,90)
  multiply=e(u.MaterialExpressionMultiply,-240,-150);set_pin(b,'RGB',multiply,'A');set_pin(grain,'RGB',multiply,'B')
 else:
  b=sample(texture(source,'diff'),u.MaterialSamplerType.SAMPLERTYPE_COLOR,-140)
  tint=e(u.MaterialExpressionConstant3Vector,-570,-380);tint.set_editor_property('constant',u.LinearColor(*color,1))
  multiply=e(u.MaterialExpressionMultiply,-240,-150);set_pin(b,'RGB',multiply,'A');set_pin(tint,'',multiply,'B')
 wire(multiply,'',u.MaterialProperty.MP_BASE_COLOR)
 normal=sample(texture(source,'nor_dx'),u.MaterialSamplerType.SAMPLERTYPE_NORMAL,300)
 wire(normal,'RGB',u.MaterialProperty.MP_NORMAL)
 rough=sample(texture(source,'rough'),u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,560)
 wire(rough,'R',u.MaterialProperty.MP_ROUGHNESS)
 MEL.recompile_material(m);assert LIB.save_loaded_asset(m)
 return m

def room_finishes(n):
 floor,t=FLOORS[n]
 return {'Floor':pbr(n,'Floor',(1.,.96,.88) if n<9 else (.96,.98,1.),floor,t),
         'Walls':pbr(n,'Walls',WALL_COLORS[n],'plastered_wall_03' if n<9 else 'white_plaster_02',2),
         'Accent':pbr(n,'Trim',TRIMS[n],'oak_veneer_01' if n<9 or n==12 else 'white_plaster_02',3),
         'Rug':pbr(n,'Rug',(1.,1.,1.),'rough_linen',16,True)}


