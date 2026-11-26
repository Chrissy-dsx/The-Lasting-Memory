"""Import the supplied 24 props as textured static meshes without editing levels."""

import json
import os
from pathlib import Path, PurePosixPath
import re
import struct
from zipfile import ZipFile


BASE = "/Game/WJYcomponent/MemoryItems/Collection24"
JSON_CHUNK = 0x4E4F534A


def unpack_model(archive, entry, item_id, working_dir):
    source_data = archive.read(entry)
    magic, version, length, json_length, kind = struct.unpack_from("<4sIIII", source_data)
    if (magic, version, length, kind) != (b"glTF", 2, len(source_data), JSON_CHUNK):
        raise ValueError(f"Invalid GLB: {entry}")

    document = json.loads(source_data[20:20 + json_length])
    source_folder = entry.rsplit("/", 1)[0]
    texture_entries = {
        name[len(source_folder) + 1:]: name
        for name in archive.namelist()
        if name.startswith(source_folder + "/textures/") and not name.endswith("/")
    }
    texture_urls = {}
    folder = working_dir / item_id
    folder.mkdir(parents=True, exist_ok=True)
    for image in document.get("images", []):
        uri = image.get("uri", "")
        if not uri or uri.startswith("data:"):
            continue
        texture = texture_entries.get(uri)
        if texture is None and item_id == "M_1_StrawberryMug":
            # The zip and the glTF use different encodings for the mug's Cyrillic prefix.
            suffix = PurePosixPath(uri).name.partition("_")[2]
            matching = [name for path, name in texture_entries.items() if path.endswith("_" + suffix)]
            if suffix and len(matching) == 1:
                texture = matching[0]
        if texture is None:
            raise ValueError(f"Missing texture {uri!r} in {entry}")
        if texture not in texture_urls:
            extension = PurePosixPath(texture).suffix.lower()
            local_name = f"T_{item_id}_{len(texture_urls) + 1:02}{extension}"
            (folder / local_name).write_bytes(archive.read(texture))
            texture_urls[texture] = local_name
        image["uri"] = texture_urls[texture]

    if item_id == "M_1_StrawberryMug":
        for index, material in enumerate(document.get("materials", []), start=1):
            material["name"] = f"Mug_{index}"

    json_data = json.dumps(document, ensure_ascii=False, separators=(",", ":")).encode()
    json_data += b" " * (-len(json_data) % 4)
    binary_chunks = source_data[20 + json_length:]
    chunks = struct.pack("<II", len(json_data), JSON_CHUNK) + json_data + binary_chunks
    mesh_source = folder / f"SM_{item_id}.glb"
    mesh_source.write_bytes(struct.pack("<4sII", b"glTF", 2, 12 + len(chunks)) + chunks)
    return mesh_source


def prepare_models(archive_path, items, working_dir):
    sources = []
    with ZipFile(archive_path) as archive:
        entries = {}
        for name in archive.namelist():
            parts = name.split("/")
            if len(parts) == 4 and parts[3] == "model.glb":
                stage = int(parts[1].split("_", 1)[0])
                entries[stage, parts[2]] = name

        for item in items:
            item_id = item["id"]
            stage = int(item["stage"])
            slug = item.get("model") or item.get("slug")
            if not re.fullmatch(r"M_[123]_[A-Za-z0-9]+", item_id):
                raise ValueError(f"Invalid item identifier: {item_id}")
            sources.append((item_id, unpack_model(archive, entries[stage, slug], item_id, working_dir)))
    return sources


def import_mesh(unreal, item_id, source):
    library = unreal.EditorAssetLibrary
    target_folder = f"{BASE}/{item_id}"
    target = f"{target_folder}/SM_{item_id}"
    if library.does_asset_exist(target):
        return library.load_asset(target)

    pipeline = unreal.InterchangeGenericAssetsPipeline()
    meshes = pipeline.get_editor_property("mesh_pipeline")
    meshes.set_editor_property("combine_static_meshes", True)
    meshes.set_editor_property("build_nanite", False)
    common = pipeline.get_editor_property("common_meshes_properties")
    common.set_editor_property("bake_meshes", True)
    common.set_editor_property("force_all_mesh_as_type", unreal.InterchangeForceMeshType.IFMT_STATIC_MESH)
    pipeline.get_editor_property("animation_pipeline").set_editor_property("import_animations", False)
    stack = unreal.InterchangePipelineStackOverride()
    stack.add_pipeline(pipeline)

    task = unreal.AssetImportTask()
    task.filename = str(source)
    task.destination_path = target_folder
    task.automated = True
    task.save = True
    task.options = stack
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    meshes = [asset for asset in task.get_objects() if isinstance(asset, unreal.StaticMesh)]
    if len(meshes) != 1:
        raise RuntimeError(f"Expected one mesh for {item_id}, found {len(meshes)}")
    mesh = meshes[0]
    if mesh.get_path_name().split(".", 1)[0] != target and not library.rename_loaded_asset(mesh, target):
        raise RuntimeError(f"Could not name mesh {target}")
    if not library.save_loaded_asset(mesh):
        raise RuntimeError(f"Could not save mesh {target}")
    return mesh


def main():
    import unreal

    project = Path(unreal.Paths.project_dir()).resolve()
    stage = project / "Saved" / "Collection24Import"
    default_manifest = project / "Content/WJYcomponent/MemoryItems/V13/SourceModels/V13_Items.json"
    manifest = Path(os.environ.get("MEMORY_COLLECTION24_MANIFEST", default_manifest))
    items = json.loads(manifest.read_text(encoding="utf-8-sig"))
    if isinstance(items, dict):
        items = items["items"]
    archive = Path(os.environ.get("MEMORY_COLLECTION24_ZIP", project.parent.parent / "download.zip"))
    if len(items) != 24 or len({item["id"] for item in items}) != 24:
        raise ValueError("Expected 24 distinct collectible models")
    report = {}
    for item_id, source in prepare_models(archive, items, stage):
        mesh = import_mesh(unreal, item_id, source)
        if not isinstance(mesh, unreal.StaticMesh):
            raise TypeError(f"Invalid mesh for {item_id}")
        bounds = mesh.get_bounds().box_extent
        slots = mesh.get_editor_property("static_materials")
        if max(bounds.x, bounds.y, bounds.z) <= 0.001 or not slots:
            raise ValueError(f"Empty mesh for {item_id}")
        if any(slot.material_interface is None for slot in slots):
            raise ValueError(f"Missing material for {item_id}")
        report[item_id] = {
            "mesh": mesh.get_path_name(),
            "size_cm": [2 * bounds.x, 2 * bounds.y, 2 * bounds.z],
            "material_slots": len(slots),
        }
        print(f"COLLECTION24_IMPORT {item_id} {report[item_id]}", flush=True)
        (stage / "mesh_report.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"COLLECTION24_IMPORT_PASS count={len(report)}", flush=True)


if __name__ == "__main__":
    main()
