import unreal
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/WJYcomponent/MemoryAI/Maps/L_MemoryAI_ModelGallery')
ES=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
camera=next((a for a in ES.get_all_level_actors() if isinstance(a,unreal.CameraActor)),None)
if camera:
    unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).set_level_viewport_camera_info(camera.get_actor_location(),camera.get_actor_rotation())
unreal.EditorAssetLibrary.sync_browser_to_objects([
 '/Game/WJYcomponent/MemoryAI/Models/Candidates_Zombies/Zombie/SK_Zombie',
 '/Game/WJYcomponent/MemoryAI/Models/Candidates_Monsters/Ghost/SK_Ghost'])
