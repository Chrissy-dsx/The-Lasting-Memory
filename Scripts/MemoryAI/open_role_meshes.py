import unreal
paths=[
 '/Game/WJYcomponent/MemoryAI/Models/Candidates_Monsters/Chicken/SK_Chicken',
 '/Game/WJYcomponent/MemoryAI/Models/Candidates_Zombies/Zombie/SK_Zombie']
unreal.get_editor_subsystem(unreal.AssetEditorSubsystem).open_editor_for_assets([unreal.load_asset(p) for p in paths])
unreal.EditorAssetLibrary.sync_browser_to_objects([
 '/Game/WJYcomponent/MemoryAI/Textures/T_Chicken_Original_BaseColor',
 '/Game/WJYcomponent/MemoryAI/Textures/T_Zombie_Original_BaseColor'])
print('ORIGINAL_ROLE_MESH_PREVIEWS_OPENED')
