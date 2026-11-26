import unreal,os,json
root=os.path.abspath(unreal.Paths.project_dir());path='/Game/WJYcomponent/MemoryItems/BP_MemoryFragment'
bp=unreal.load_asset(path);mesh=unreal.load_asset('/Game/WJYcomponent/MemoryItems/SM_MemoryStar')
assert bp and mesh
bounds=mesh.get_bounds()
# The star's thin axis may change with OBJ importer axis conversion. When
# imported into the XY plane, rotate its source Y-up direction onto world Z.
rotation=unreal.Rotator(roll=90) if bounds.box_extent.z<min(bounds.box_extent.x,bounds.box_extent.y) else unreal.Rotator()
transform=unreal.Transform(rotation=rotation)
corners=[unreal.MathLibrary.transform_location(transform,bounds.origin+unreal.Vector(x*bounds.box_extent.x,y*bounds.box_extent.y,z*bounds.box_extent.z)) for x in [-1,1] for y in [-1,1] for z in [-1,1]]
minimum=min(p.z for p in corners);height=max(p.z for p in corners)-minimum
assert height>50,(bounds,height)
ss=unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem);lib=unreal.SubobjectDataBlueprintFunctionLibrary
for h in ss.k2_gather_subobject_data_for_blueprint(bp):
    component=lib.get_object(ss.k2_find_subobject_data_from_handle(h))
    if isinstance(component,unreal.StaticMeshComponent) and component.get_name().startswith('ItemMesh'):
        component.set_relative_rotation(rotation,False,False);component.set_relative_location(unreal.Vector(0,0,-minimum),False,False)
        component.set_mobility(unreal.ComponentMobility.MOVABLE)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo=unreal.get_default_object(bp.generated_class());cdo.set_editor_property('rotate_item',True);cdo.set_editor_property('rotation_degrees_per_second',60.0)
visual=cdo.get_editor_property('item_mesh')
visual.set_editor_property('relative_rotation',rotation)
visual.set_editor_property('relative_location',unreal.Vector(0,0,-minimum))
visual.set_editor_property('mobility',unreal.ComponentMobility.MOVABLE)
assert abs(visual.get_editor_property('relative_rotation').roll-rotation.roll)<.01
assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
report={'upright_height_cm':height,'mesh_rotation':str(rotation),'mesh_bottom_offset_cm':-minimum,'rotation_degrees_per_second':60,'seconds_per_full_turn':6}
json.dump(report,open(os.path.join(root,'Saved/MemoryStar_rotation_install.json'),'w'),indent=2)
print('UPRIGHT_ROTATING_STARS_SAVED',json.dumps(report),flush=True)
