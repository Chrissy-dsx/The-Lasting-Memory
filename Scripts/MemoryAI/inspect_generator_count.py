import unreal,os
root=os.path.abspath(unreal.Paths.project_dir())
bp=unreal.load_asset('/Game/PROCEEDDURALDUNGEON/GENERATER')
cdo=unreal.get_default_object(bp.generated_class())
print('GENERATOR_COUNT_DEFAULT',cdo.get_editor_property('Room Amount'))
task=unreal.AssetExportTask();task.object=bp;task.filename=os.path.join(root,'Saved/Generator_count_inspection.copy');task.automated=True;task.prompt=False;task.replace_identical=True
print('GENERATOR_GRAPH_EXPORTED',unreal.Exporter.run_asset_export_task(task))
