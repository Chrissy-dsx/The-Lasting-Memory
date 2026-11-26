"""V1.3 stage-room manifest and three inspectable PCG generation graphs.
Run only in the new target PCG1 editor, after compiling MemoryAI.
"""
from pathlib import Path
import json
import unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
EXPECTED=Path(r"D:/workplace/Unreal Engine Projects/SD5990/stealth_game_ui_kit/stealth_game_ui_kit/PCG1").resolve()
if ROOT!=EXPECTED:
    raise RuntimeError("V1.3 installer requires the explicitly selected NEW project, got "+str(ROOT))
LIB=unreal.EditorAssetLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
DEST="/Game/WJYcomponent/Narrative/PCG"
SOURCES=[f"/Game/PROCEEDDURALDUNGEON/{x}" for x in ("童年时期","青年时期","老年时期")]
LIB.make_directory(DEST)
catalog=unreal.load_asset(DEST+"/DA_StageRoomCatalog")
if not catalog:
    factory=unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class",unreal.MemoryRoomCatalog)
    catalog=TOOLS.create_asset("DA_StageRoomCatalog",DEST,unreal.MemoryRoomCatalog,factory)
if not catalog:
    raise RuntimeError("Cannot create stage room catalog")

# A complete scan is required, not a fixed hard-coded name shortlist. Redirectors
# are excluded by class and canonical loaded paths provide the de-duplication key.
stages=[]
all_classes=[]
source_report=[]
for folder in SOURCES:
    if not LIB.does_directory_exist(folder):
        raise RuntimeError("Missing required stage source directory "+folder)
    by_path={}
    for package in sorted(LIB.list_assets(folder,recursive=True,include_folder=False)):
        data=LIB.find_asset_data(package)
        if str(data.asset_class_path.asset_name)!="Blueprint":
            continue
        cls=LIB.load_blueprint_class(package)
        if not cls:
            raise RuntimeError("Unloadable room Blueprint "+package)
        path=cls.get_path_name()
        if not path.startswith(folder+"/"):
            raise RuntimeError("Cross-stage or stale room redirect: "+package+" -> "+path)
        by_path[path]=cls
    if not by_path:
        raise RuntimeError("No effective room Blueprints in "+folder)
    row=unreal.MemoryStageRoomList()
    row.set_editor_property("source_directory",folder)
    refs=[unreal.SoftClassPath(path) for path in sorted(by_path)]
    try:
        row.set_editor_property("room_classes",refs)
    except TypeError:
        row.set_editor_property("room_classes",[by_path[path] for path in sorted(by_path)])
    stages.append(row)
    all_classes.extend(by_path.values())
    source_report.append({"directory":folder,"expected_types":len(by_path),"classes":sorted(by_path)})

# Read-only geometry audit mode: no asset/catalog saves and no generation.
if "-V13InspectRooms" in unreal.SystemLibrary.get_command_line():
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    report=[]
    def v(p):
        return [round(p.x,3),round(p.y,3),round(p.z,3)]
    for cls in all_classes:
        actor=actors.spawn_actor_from_class(cls,unreal.Vector(0,0,0))
        if not actor:
            raise RuntimeError("Cannot inspect room "+cls.get_path_name())
        try:
            row={"class":cls.get_path_name(),"boxes":[],"arrows":[],"meshes":[]}
            for box in actor.get_components_by_class(unreal.BoxComponent):
                if box.get_name().startswith("overlapbox"):
                    row["boxes"].append({"name":box.get_name(),"center":v(box.get_world_location()),
                        "extent":v(box.get_scaled_box_extent())})
            for arrow in actor.get_components_by_class(unreal.ArrowComponent):
                parent=arrow.get_attach_parent()
                row["arrows"].append({"name":arrow.get_name(),"parent":parent.get_name() if parent else "",
                    "position":v(arrow.get_world_location()),"rotation":str(arrow.get_world_rotation())})
            for mesh in actor.get_components_by_class(unreal.StaticMeshComponent):
                if mesh.get_editor_property("static_mesh"):
                    origin,extent,radius=unreal.SystemLibrary.get_component_bounds(mesh)
                    row["meshes"].append({"name":mesh.get_name(),"origin":v(origin),"extent":v(extent)})
            report.append(row)
        finally:
            actors.destroy_actor(actor)
    output=ROOT/"Saved"/"V13"/"stage_template_geometry.json"
    output.parent.mkdir(parents=True,exist_ok=True)
    output.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding="utf-8")
    print("V13_INSPECTED_STAGE_ROOMS",len(report),str(output),flush=True)
    raise SystemExit(0)

end_class=LIB.load_blueprint_class("/Game/PROCEEDDURALDUNGEON/end-wall")
if not end_class:
    raise RuntimeError("Missing shared boundary/end-wall class")
catalog.set_editor_property("rooms",[])
catalog.set_editor_property("stages",stages)
catalog.set_editor_property("end_wall_class",end_class)
catalog.set_editor_property("room_pool",[])
catalog.set_editor_property("start_room",-1)
outcome=unreal.MemoryRoomPlanner.bake_additional_rooms(catalog,all_classes)
if not outcome.startswith("PASS"):
    raise RuntimeError(outcome)
boundary_report=[]
for room in catalog.get_editor_property("rooms"):
    if not room.get_editor_property("footprints"):
        raise RuntimeError("Room missing footprint/entry geometry "+room.get_editor_property("room_class").get_path_name())
    gaps=[]
    for gap in room.get_editor_property("boundary_openings"):
        transform=gap.get_editor_property("local_transform")
        position=transform.translation
        gaps.append({"position":[position.x,position.y,position.z],
            "yaw":transform.rotation.rotator().yaw,"width":gap.get_editor_property("half_extent").y*2})
    boundary_report.append({"class":room.get_editor_property("room_class").get_path_name(),"openings":gaps})
    print("V13_BOUNDARY_BAKE",boundary_report[-1],flush=True)

def graph(name):
    result=unreal.load_asset(DEST+"/"+name)
    if not result:
        result=TOOLS.create_asset(name,DEST,unreal.PCGGraph,unreal.PCGGraphFactory())
    if not isinstance(result,unreal.PCGGraph):
        raise RuntimeError("Cannot create PCG graph "+name)
    return result

rooms_graph=graph("PCG_ChapterRooms")
items_graph=graph("PCG_MemoryItems")
shadows_graph=graph("PCG_ForgettingShadows")
population_graph=graph("PCG_RoomMemoryPopulation")
result=unreal.MemoryChapterPCGSetup.configure_room_graph(rooms_graph,end_class)
if not result.startswith("PASS"):
    raise RuntimeError(result)
shadow=LIB.load_blueprint_class("/Game/WJYcomponent/MemoryAI/SHADOW_OF_FORGETTING/Blueprints/BP_ForgettingShadow")
fragment=LIB.load_blueprint_class("/Game/WJYcomponent/MemoryItems/BP_MemoryFragment")
result2=unreal.MemoryPCGSetup.configure_population_graphs(population_graph,items_graph,shadows_graph,shadow,fragment)
if not result2.startswith("PASS"):
    raise RuntimeError(result2)
for asset in (catalog,rooms_graph,items_graph,shadows_graph,population_graph):
    if not LIB.save_loaded_asset(asset):
        raise RuntimeError("Could not save "+asset.get_path_name())
spawner=unreal.load_asset("/Game/WJYcomponent/MemoryAI/DANGO/Blueprints/BP_MemoryAISpawner")
if not spawner:
    raise RuntimeError("Missing gameplay population spawner Blueprint")
unreal.BlueprintEditorLibrary.compile_blueprint(spawner)
unreal.get_default_object(spawner.generated_class()).set_editor_property("room_population_graph",population_graph)
if not LIB.save_loaded_asset(spawner):
    raise RuntimeError("Could not save population graph reference")

checks=unreal.MemoryRoomPlanner.validate_stage_plans(catalog,6)
if not checks.startswith("PASS"):
    raise RuntimeError(checks)
report={"sources":source_report,"catalog":catalog.get_path_name(),"rooms_graph":result,"population_graph":result2,
    "boundary_cap_width":catalog.get_editor_property("boundary_cap_width"),"boundary_cap_center_y":catalog.get_editor_property("boundary_cap_center_y"),"boundary_openings":boundary_report,
        "planning_checks":checks,"graph_paths":[x.get_path_name() for x in (rooms_graph,items_graph,shadows_graph,population_graph)]}
destination=ROOT/"Saved"/"V13"/"room_pcg_install.json"
destination.parent.mkdir(parents=True,exist_ok=True)
destination.write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding="utf-8")
print("V13_ROOM_PCG_INSTALLED",json.dumps(report,ensure_ascii=False),flush=True)
