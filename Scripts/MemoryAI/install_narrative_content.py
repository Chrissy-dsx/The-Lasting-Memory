"""Install narrative audio and bake the additional room classes into the existing catalog.

Run normally in the Unreal editor. To regenerate the original music and effects,
run with a desktop Python that has NumPy, passing --generate-audio. FamilyVoice
WAVs are from Windows' Mandarin Huihui voice and are trimmed by that mode.
"""

from pathlib import Path
import re
import sys
import wave

ASSET_ROOT = "/Game/WJYcomponent/Narrative/Audio"
CATALOG_PATH = "/Game/PROCEEDDURALDUNGEON/DA_RoomPlacementCatalog"
ROOM_ROOT = "/Game/PROCEEDDURALDUNGEON/"
ROOM_NAMES = tuple(f"roomWJY{i}" for i in range(1, 13)) + (
    "room_Sun02", "room_Sun03", "room_Sun04", "roomFJH2", "roomFJH3", "roomChristmas",
)
AUDIO = {
    "S_NarrativeMusic": True,
    "S_StorageAmbience": True,
    "S_UIClick": False,
    "S_MemoryPickup": False,
    "S_ThreatHeartbeat": True,
    **{f"S_FamilyVoice{i:02d}": False for i in range(1, 5)},
}


def configure_cook_label(unreal, lib, tools, project):
    # Assets loaded by path from C++ are not all reachable through the start map.
    native = project / "Plugins" / "MemoryAI" / "Source" / "MemoryAI" / "Private"
    storage = (native / "MemoryStorage.cpp").read_text(encoding="utf-8-sig")
    prefixes = dict(re.findall(r'#define (\w+) TEXT\("(/Game/[^"]+/)"\)', storage))
    paths = set()
    for prefix, asset in re.findall(r'LoadStorageAsset<\w+>\((?:(\w+) )?TEXT\("([^"]+)"\)\)', storage):
        path = prefixes.get(prefix, "") + asset
        if path.startswith("/Game/"):
            paths.add(path)
    items = (native / "MemoryItemLibrary.cpp").read_text(encoding="utf-8-sig")
    paths.update(re.findall(r'TEXT\("(/Game/[^"]+)"\)', items))
    paths.add(CATALOG_PATH + ".DA_RoomPlacementCatalog")
    assets = [unreal.load_asset(path) for path in sorted(paths)]
    if not all(assets):
        raise RuntimeError("At least one runtime asset is missing from the cook label")
    folder = "/Game/WJYcomponent/Narrative"
    name = "PAL_LastingMemories"
    label = unreal.load_asset(folder + "/" + name) if lib.does_asset_exist(folder + "/" + name) else None
    if not label:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.PrimaryAssetLabel)
        label = tools.create_asset(name, folder, unreal.PrimaryAssetLabel, factory)
    if not label:
        raise RuntimeError("Unable to create narrative cook label")
    rules = label.get_editor_property("rules")
    rules.set_editor_property("cook_rule", unreal.PrimaryAssetCookRule.ALWAYS_COOK)
    label.set_editor_property("rules", rules)
    label.set_editor_property("label_assets_in_my_directory", True)
    label.set_editor_property("explicit_assets", assets)
    if not lib.save_loaded_asset(label):
        raise RuntimeError("Unable to save narrative cook label")
    print(f"NARRATIVE_COOK explicit assets={len(assets)} plus Narrative folder", flush=True)


def install():
    import unreal

    source = Path(unreal.Paths.project_dir()).resolve() / "Saved" / "NarrativeAudio"
    lib = unreal.EditorAssetLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    catalog = unreal.load_asset(CATALOG_PATH)
    if not catalog:
        raise RuntimeError(f"Missing existing room catalog: {CATALOG_PATH}")

    classes = {name: lib.load_blueprint_class(ROOM_ROOT + name) for name in ROOM_NAMES}
    missing_classes = [name for name, cls in classes.items() if not cls]
    if missing_classes:
        raise RuntimeError("Missing room Blueprint classes: " + ", ".join(missing_classes))

    # Preflight each source before making editor changes.
    for name in AUDIO:
        with wave.open(str(source / (name + ".wav")), "rb") as wav:
            if wav.getsampwidth() != 2 or wav.getnchannels() not in (1, 2) or not wav.getnframes():
                raise ValueError(f"Expected non-empty 16-bit mono/stereo PCM WAV: {name}")

    existing = {
        row.get_editor_property("room_class").get_path_name()
        for row in catalog.get_editor_property("rooms")
        if row.get_editor_property("room_class")
    }
    unbaked = [cls for cls in classes.values() if cls.get_path_name() not in existing]
    if unbaked:
        outcome = unreal.MemoryRoomPlanner.bake_additional_rooms(catalog, unbaked)
        if not outcome.startswith("PASS"):
            raise RuntimeError(outcome)
        baked = {
            row.get_editor_property("room_class").get_path_name()
            for row in catalog.get_editor_property("rooms")
            if row.get_editor_property("room_class")
        }
        if any(cls.get_path_name() not in baked for cls in classes.values()):
            raise RuntimeError("Room bake did not register all target classes")
        if not lib.save_loaded_asset(catalog):
            raise RuntimeError("Could not save the existing room catalog")
        print(f"NARRATIVE_ROOMS {outcome}; newly baked={len(unbaked)}", flush=True)
    else:
        print("NARRATIVE_ROOMS all target definitions are already baked", flush=True)

    tasks = []
    for name in AUDIO:
        if lib.does_asset_exist(ASSET_ROOT + "/" + name):
            continue
        task = unreal.AssetImportTask()
        task.filename = str(source / (name + ".wav"))
        task.destination_path = ASSET_ROOT
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = False
        tasks.append(task)
    if tasks:
        tools.import_asset_tasks(tasks)

    for name, looping in AUDIO.items():
        sound = unreal.load_asset(ASSET_ROOT + "/" + name)
        if not isinstance(sound, unreal.SoundWave):
            raise RuntimeError(f"Missing imported SoundWave: {name}")
        sound.set_editor_property("looping", looping)
        if not lib.save_loaded_asset(sound):
            raise RuntimeError(f"Could not save imported SoundWave: {name}")
        print(f"NARRATIVE_AUDIO {name} duration={sound.get_editor_property('duration'):.3f} loop={looping}", flush=True)

    for image_name in ("T_FamilyAlbum", "T_MenuAlbum"):
        album_path = source.parent / "NarrativeArt" / (image_name + ".png")
        if not album_path.is_file() or lib.does_asset_exist("/Game/WJYcomponent/Narrative/" + image_name):
            continue
        album_task = unreal.AssetImportTask()
        album_task.filename = str(album_path)
        album_task.destination_path = "/Game/WJYcomponent/Narrative"
        album_task.destination_name = image_name
        album_task.automated = True
        album_task.replace_existing = True
        tools.import_asset_tasks([album_task])
        album = unreal.load_asset("/Game/WJYcomponent/Narrative/" + image_name)
        if not isinstance(album, unreal.Texture2D):
            raise RuntimeError("Missing imported family album texture")
        album.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        album.set_editor_property("never_stream", True)
        if not lib.save_loaded_asset(album):
            raise RuntimeError("Could not save family album texture")
        print(f"NARRATIVE_ART {image_name} imported", flush=True)
    configure_cook_label(unreal, lib, tools, source.parent.parent)


def generate_audio():
    import numpy as np

    rate = 48000
    tau = 2 * np.pi
    random = np.random.default_rng(13544)
    source = Path(__file__).resolve().parents[2] / "Saved" / "NarrativeAudio"
    source.mkdir(parents=True, exist_ok=True)

    def time(seconds):
        return np.arange(round(rate * seconds), dtype=np.float64) / rate

    def midi(note):
        return 440.0 * 2 ** ((note - 69) / 12)

    def soft_envelope(t, length, attack, release):
        return np.sin(np.pi / 2 * np.clip(t / attack, 0, 1)) ** 2 * np.sin(
            np.pi / 2 * np.clip((length - t) / release, 0, 1)
        ) ** 2

    def place(stereo, sample, start, volume, pan=0.0):
        i = round(start * rate) % len(stereo)
        pan_r = np.pi / 4 * (1 + pan)
        samples = sample[:, None] * (volume * np.array([np.cos(pan_r), np.sin(pan_r)]))
        first = min(len(stereo) - i, len(sample))
        stereo[i:i + first] += samples[:first]
        if first < len(samples):
            stereo[:len(samples) - first] += samples[first:]

    def write(name, samples, peak):
        vmax = np.max(np.abs(samples))
        samples = samples * (peak / max(vmax, 1.e-7))
        pcm = np.round(np.clip(samples, -1, 1) * 32767).astype('<i2')
        with wave.open(str(source / (name + ".wav")), "wb") as wav:
            wav.setnchannels(1 if pcm.ndim == 1 else pcm.shape[1])
            wav.setsampwidth(2)
            wav.setframerate(rate)
            wav.writeframes(pcm.tobytes())
        print(f"{name} {len(pcm) / rate:.3f}s peak={20*np.log10(peak):.1f}dBFS", flush=True)

    # Original, slowly breathing felt-piano miniature over an unobtrusive harmonic bed.
    music = np.zeros((32 * rate, 2))
    chords = ((50, 57, 60, 64), (46, 53, 57, 60), (53, 57, 60, 67), (48, 55, 62, 64))
    for bar, chord in enumerate(chords):
        t = time(11)
        env = soft_envelope(t, 11, 3.1, 4.2)
        for j, note in enumerate(chord):
            f = midi(note)
            s = (np.sin(tau * f * t + .3 * j) + .18 * np.sin(tau * (f * 2.001) * t)) * env
            place(music, s, bar * 8 - 1.5, .027 / (1 + .22 * j), -.58 + .36 * j)

    motif = (
        (1.2, 69), (2.8, 72), (4.4, 74), (6.8, 76), (9.2, 72), (11.6, 69),
        (13.8, 67), (17.4, 69), (19.1, 72), (20.8, 76), (23.4, 74), (25.3, 72),
        (27.0, 67), (29.6, 64),
    )
    for j, (when, note) in enumerate(motif):
        t = time(4.8)
        f = midi(note)
        body = np.sin(tau * f * t) * np.exp(-t / 1.33)
        body += .22 * np.sin(tau * f * 2.004 * t) * np.exp(-t / .58)
        body += .063 * np.sin(tau * f * 3.017 * t) * np.exp(-t / .24)
        body += .038 * np.sin(tau * (f - .62) * t + .23) * np.exp(-t / 1.5)
        place(music, body * soft_envelope(t, 4.8, .022, .9), when, .084 if j % 4 == 0 else .064, -.36 + .18 * (j % 5))
    clean = music.copy()
    for delay, gain, flip in ((.079, .18, True), (.143, .17, False), (.213, .12, True), (.347, .10, False),
                              (.521, .073, True), (.771, .042, True), (1.12, .025, False)):
        music += gain * np.roll(clean[:, ::-1] if flip else clean, round(delay * rate), axis=0)
    write("S_NarrativeMusic", music, .14)

    # Circular filtering and integer-period modulation avoid seams in the room tone.
    room_seconds = 24
    t = time(room_seconds)
    bins = np.fft.rfftfreq(len(t), 1 / rate)
    shape = (bins / (bins + 25)) * (1 / (1 + (bins / 290) ** 1.6))
    shape *= 1 / (1 + (bins / 1700) ** 4)
    def filtered_noise():
        signal = np.fft.irfft(np.fft.rfft(random.normal(0, 1, len(t))) * shape, n=len(t))
        return signal / np.std(signal)
    breeze = (.76 + .14 * np.sin(tau * t / room_seconds) + .1 * np.cos(3 * tau * t / room_seconds))
    center = .008 * filtered_noise() * breeze + .002 * np.sin(tau * 100 * t) + .001 * np.sin(tau * 150 * t)
    ambience = np.column_stack((center + .0023 * filtered_noise(), center + .0023 * filtered_noise()))
    write("S_StorageAmbience", ambience, .046)

    t = time(.125)
    click = (np.sin(tau * 740 * t) + .18 * np.sin(tau * 1190 * t)) * np.exp(-t / .032)
    write("S_UIClick", click * soft_envelope(t, .125, .009, .03), .11)

    pickup = np.zeros((round(.82 * rate), 2))
    for j, note in enumerate((72, 76, 79)):
        t = time(.59)
        f = midi(note)
        bell = (np.sin(tau * f * t) + .19 * np.sin(tau * f * 2.008 * t) * np.exp(-t / .17))
        bell *= np.exp(-t / .24) * soft_envelope(t, .59, .015, .11)
        place(pickup, bell, j * .076, 1.0 - j * .15, (j - 1) * .3)
    write("S_MemoryPickup", pickup, .18)

    heartbeat = np.zeros(round(1.5 * rate))
    t = time(.2)
    for when in (.06, .81):
        for offset, frequency, strength in ((0, 57, 1.0), (.16, 70, .59)):
            start = round((when + offset) * rate)
            phase = tau * (frequency * t - 24 * t ** 2)
            sound = (np.sin(phase) + .20 * np.sin(phase * 1.62)) * np.exp(-t / .047)
            heartbeat[start:start+len(t)] += strength * sound * soft_envelope(t, .2, .014, .05)
    write("S_ThreatHeartbeat", heartbeat, .16)

    for i in range(1, 5):
        name = f"S_FamilyVoice{i:02d}"
        with wave.open(str(source / (name + ".wav")), "rb") as wav:
            if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) != (1, 2, rate):
                raise ValueError(f"Expected 48 kHz mono 16-bit voice: {name}")
            samples = np.frombuffer(wav.readframes(wav.getnframes()), dtype='<i2').astype(np.float64) / 32768
        active = np.flatnonzero(np.abs(samples) > .002)
        if active.size == 0:
            raise ValueError(f"Voice is silent: {name}")
        # Keep soft word onsets and 120 ms at both ends, removing only outer silence.
        samples = samples[max(0, active[0] - 5760):min(len(samples), active[-1] + 5760)]
        fade = np.linspace(0, 1, 432)
        samples[:len(fade)] *= fade
        samples[-len(fade):] *= fade[::-1]
        write(name, samples, .53)


if "--generate-audio" in sys.argv:
    generate_audio()
else:
    install()
