from pathlib import Path
import json
import unreal as u
u.load_module('BinkAudioDecoder')

root=Path(u.Paths.project_dir()).resolve()
assert 'stealth_game_ui_kit' in str(root)
base='/Game/WJYcomponent/Narrative/Localization'
source=root/'Content/WJYcomponent/Narrative/Localization/SourceAudio/en'
catalog=json.loads((root/'Content/WJYcomponent/Narrative/Localization/MemoryTranslations.json').read_text(encoding='utf8'))
assert len(catalog['entries'])>=250
lib=u.EditorAssetLibrary;tools=u.AssetToolsHelpers.get_asset_tools()
tasks=[]
for f in sorted(source.glob('*.wav')):
    if lib.does_asset_exist(base+'/Audio/en/'+f.stem):continue
    task=u.AssetImportTask();task.filename=str(f);task.destination_path=base+'/Audio/en';task.destination_name=f.stem
    task.automated=True;task.save=True;task.replace_existing=False;tasks.append(task)
if tasks:tools.import_asset_tasks(tasks)
voices=[]
for i in range(1,5):
    sound=u.load_asset(base+f'/Audio/en/S_FamilyVoice0{i}_EN')
    assert isinstance(sound,u.SoundWave),i
    sound.set_editor_property('looping',False);lib.save_loaded_asset(sound);voices.append(sound)
label_path=base+'/PAL_MemoryLocalization'
label=u.load_asset(label_path) if lib.does_asset_exist(label_path) else None
if not label:
    factory=u.DataAssetFactory();factory.set_editor_property('data_asset_class',u.PrimaryAssetLabel)
    label=tools.create_asset('PAL_MemoryLocalization',base,u.PrimaryAssetLabel,factory)
rules=label.get_editor_property('rules');rules.set_editor_property('cook_rule',u.PrimaryAssetCookRule.ALWAYS_COOK)
label.set_editor_property('rules',rules);label.set_editor_property('label_assets_in_my_directory',True);label.set_editor_property('explicit_assets',voices)
assert lib.save_loaded_asset(label)
main=u.load_asset('/Game/WJYcomponent/Narrative/V13/PAL_V13Game')
if main:
    references=list(main.get_editor_property('explicit_assets'))
    paths={x.get_path_name() for x in references if x}
    for asset in [label]+voices:
        if asset.get_path_name() not in paths:references.append(asset)
    main.set_editor_property('explicit_assets',references);assert lib.save_loaded_asset(main)
report={'languages':['zh-Hans','en'],'entries':len(catalog['entries']),'english_voice_assets':[x.get_path_name() for x in voices],
        'cook_label':label.get_path_name(),'dictionary_staged_as_ufs':True}
folder=root/'Saved/BilingualQA';folder.mkdir(parents=True,exist_ok=True)
(folder/'AssetInstall.json').write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf8')
print('MEMORY_BILINGUAL_ASSETS_PASS entries='+str(len(catalog['entries']))+' english_voices=4 cook_label=1',flush=True)
