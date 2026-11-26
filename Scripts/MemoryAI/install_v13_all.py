from pathlib import Path
import runpy,json
import unreal as u
root=Path(u.Paths.project_dir()).resolve()
assert 'stealth_game_ui_kit' in str(root)
files=['install_v13_items.py'] if '-V13ItemsOnly' in u.SystemLibrary.get_command_line() else ['install_v13_room_pcg.py','install_v13_behavior.py','install_v13_items.py']
for file in files:
    print('V13_INSTALL_START',file,flush=True)
    runpy.run_path(str(root/'Scripts/MemoryAI'/file),run_name='__main__')
art=root/'Content/WJYcomponent/Narrative/V13/SourceArt'
for f in art.glob('*.png'):
    if not u.EditorAssetLibrary.does_asset_exist('/Game/WJYcomponent/Narrative/V13/Art/'+f.stem):
        t=u.AssetImportTask();t.filename=str(f);t.destination_path='/Game/WJYcomponent/Narrative/V13/Art';t.destination_name=f.stem;t.automated=True;t.save=True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
shadow_mat_path='/Game/WJYcomponent/Narrative/V13/Materials/M_ShadowBillboard'
if not u.EditorAssetLibrary.does_asset_exist(shadow_mat_path):
    m=u.AssetToolsHelpers.get_asset_tools().create_asset('M_ShadowBillboard','/Game/WJYcomponent/Narrative/V13/Materials',u.Material,u.MaterialFactoryNew())
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED);m.set_editor_property('two_sided',True)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT);m.set_editor_property('opacity_mask_clip_value',.22)
    e=u.MaterialEditingLibrary.create_material_expression(m,u.MaterialExpressionTextureSample,-300,0)
    e.set_editor_property('texture',u.load_asset('/Game/WJYcomponent/Narrative/V13/Art/T_ShadowBillboard'))
    u.MaterialEditingLibrary.connect_material_property(e,'RGB',u.MaterialProperty.MP_EMISSIVE_COLOR)
    u.MaterialEditingLibrary.connect_material_property(e,'A',u.MaterialProperty.MP_OPACITY_MASK)
    u.MaterialEditingLibrary.recompile_material(m);assert u.EditorAssetLibrary.save_loaded_asset(m)
audio=root/'Content/WJYcomponent/Narrative/V13/SourceAudio'
tasks=[]
for f in sorted(audio.glob('*.wav')):
    if u.EditorAssetLibrary.does_asset_exist('/Game/WJYcomponent/Narrative/V13/Audio/'+f.stem):continue
    t=u.AssetImportTask();t.filename=str(f);t.destination_path='/Game/WJYcomponent/Narrative/V13/Audio';t.destination_name=f.stem;t.automated=True;t.save=True;t.replace_existing=True;tasks.append(t)
if tasks:u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for f in sorted(audio.glob('*.wav')):
    sound=u.load_asset('/Game/WJYcomponent/Narrative/V13/Audio/'+f.stem)
    assert isinstance(sound,u.SoundWave),f
    sound.set_editor_property('looping',f.stem in ('S_ItemChime','S_Rain'))
    u.EditorAssetLibrary.save_loaded_asset(sound)
print('V13_AUDIO_INSTALLED',len(tasks),flush=True)
# Root catalog and all V13 material/AI references must be cookable through soft paths.
lib=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools()
path='/Game/WJYcomponent/Narrative/V13/PAL_V13Game'
label=u.load_asset(path) if lib.does_asset_exist(path) else None
if not label:
    factory=u.DataAssetFactory();factory.set_editor_property('data_asset_class',u.PrimaryAssetLabel)
    label=tools.create_asset('PAL_V13Game','/Game/WJYcomponent/Narrative/V13',u.PrimaryAssetLabel,factory)
assets=[]
for folder in ['/Game/WJYcomponent/Narrative','/Game/WJYcomponent/MemoryItems/V13','/Game/WJYcomponent/MemoryItems/Collection24','/Game/WJYcomponent/AI']:
    for name in lib.list_assets(folder,True,False):
        if 'PAL_V13Game' in name:continue
        data=lib.find_asset_data(name)
        if str(data.asset_class_path.asset_name)=='ObjectRedirector':continue
        asset=u.load_asset(name)
        if asset:assets.append(asset)
rules=label.get_editor_property('rules');rules.set_editor_property('cook_rule',u.PrimaryAssetCookRule.ALWAYS_COOK)
label.set_editor_property('rules',rules);label.set_editor_property('label_assets_in_my_directory',True);label.set_editor_property('explicit_assets',assets)
assert lib.save_loaded_asset(label)
print('V13_ALL_INSTALLED',len(assets),flush=True)
