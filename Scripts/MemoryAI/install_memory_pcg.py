import unreal,os,json
root=os.path.abspath(unreal.Paths.project_dir())
folder='/Game/WJYcomponent/MemoryAI/DANGO/PCG'
unreal.EditorAssetLibrary.make_directory(folder)
at=unreal.AssetToolsHelpers.get_asset_tools()
graph=unreal.load_asset(folder+'/PCG_RoomMemoryPopulation')
if not graph:
    factory=unreal.PCGGraphFactory()
    graph=at.create_asset('PCG_RoomMemoryPopulation',folder,unreal.PCGGraph,factory)
assert graph
shadow=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow')
fragment=unreal.EditorAssetLibrary.load_blueprint_class('/Game/WJYcomponent/MemoryItems/BP_MemoryFragment')
result=unreal.MemoryPCGSetup.configure_graph(graph,shadow,fragment)
assert result.startswith('PASS'),result
assert unreal.EditorAssetLibrary.save_loaded_asset(graph)
bp=unreal.load_asset('/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_MemoryAISpawner')
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo=unreal.get_default_object(bp.generated_class());cdo.set_editor_property('room_population_graph',graph)
assert unreal.EditorAssetLibrary.save_loaded_asset(bp)
world=unreal.EditorLoadingAndSavingUtils.load_map('/Game/ThirdPerson/Lvl_ThirdPerson')
actors=unreal.GameplayStatics.get_all_actors_of_class(world,unreal.MemoryAISpawner)
assert len(actors)==1,len(actors)
actors[0].set_editor_property('room_population_graph',graph)
assert unreal.EditorLoadingAndSavingUtils.save_map(world,'/Game/ThirdPerson/Lvl_ThirdPerson')
visual=unreal.get_default_object(fragment).get_editor_property('item_mesh')
assert abs(visual.get_editor_property('relative_rotation').roll-90)<.1
report={'graph':graph.get_path_name(),'configuration':result,'spawners':len(actors),'star_roll':visual.get_editor_property('relative_rotation').roll,'pickup_checks':unreal.MemoryItemsSetup.run_checks(world)}
assert report['pickup_checks'].startswith('PASS'),report
json.dump(report,open(os.path.join(root,'Saved/MemoryPCG_install.json'),'w'),indent=2)
print('MEMORY_PCG_INSTALLED',json.dumps(report),flush=True)

