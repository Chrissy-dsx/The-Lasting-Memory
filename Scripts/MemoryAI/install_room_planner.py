import unreal,os,json
root=os.path.abspath(unreal.Paths.project_dir())
path='/Game/PROCEEDDURALDUNGEON/DA_RoomPlacementCatalog'
catalog=unreal.load_asset(path)
if not catalog:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.MemoryRoomCatalog)
    catalog=unreal.AssetToolsHelpers.get_asset_tools().create_asset('DA_RoomPlacementCatalog','/Game/PROCEEDDURALDUNGEON',unreal.MemoryRoomCatalog,factory)
assert catalog
generator=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/GENERATER')
start=unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/roomFJH1')
wall=unreal.EditorAssetLibrary.load_blueprint_class('/Game/PROCEEDDURALDUNGEON/end-wall')
report={'install':unreal.MemoryRoomPlanner.install_planner(generator,catalog,start,wall)}
print('ROOM_PLANNER_INSTALL',report['install'],flush=True)
assert report['install'].startswith('PASS'),report
report['checks']=unreal.MemoryRoomPlanner.validate_plans(catalog,1000,10)
print('ROOM_PLANNER_CHECKS',report['checks'],flush=True)
assert report['checks'].startswith('PASS'),report
report['larger_count_checks']=unreal.MemoryRoomPlanner.validate_plans(catalog,100,25)
assert report['larger_count_checks'].startswith('PASS'),report
assert unreal.EditorAssetLibrary.save_loaded_asset(catalog)
assert unreal.EditorAssetLibrary.save_loaded_asset(generator)
report['templates']=[{'class':r.get_editor_property('room_class').get_path_name(),'footprints':len(r.get_editor_property('footprints')),'exits':len(r.get_editor_property('exits'))} for r in catalog.get_editor_property('rooms')]
json.dump(report,open(os.path.join(root,'Saved/RoomPlanner_install_validation.json'),'w'),indent=2)
print('ROOM_PLANNER_INSTALLED_AND_VALIDATED',json.dumps(report),flush=True)
