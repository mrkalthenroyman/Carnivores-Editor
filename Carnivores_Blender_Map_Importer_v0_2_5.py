"""Carnivores MAP/RSC terrain importer for Blender.

Version 0.2.5 (Imporve5)

This implementation reconstructs the terrain surface and static RSC model
placements from the original MAP/RSC/PRJ layouts and renderer rules, with
corrected Blender Y-axis orientation, face winding, and texture V mapping.

Supported terrain layouts:
- Carnivores (1998): 512 x 512, byte texture indices and byte FMap.
- Carnivores 2 / Ice Age: 1024 x 1024, 16-bit texture indices and FMap.

No third-party Python packages are required inside Blender.
"""

import math
import os
import re
import struct
import sys
from array import array
from dataclasses import dataclass
from typing import Dict, List, Optional, Sequence, Tuple

bl_info = {
    "name": "Carnivores Map Importer v0.2.5",
    "author": "OpenAI",
    "version": (0, 2, 5),
    "blender": (3, 6, 0),
    "location": "File > Import > Carnivores Map (.map) [Imporve5]",
    "description": "Imporve5: Import Carnivores terrain and static objects with corrected orientation",
    "category": "Import-Export",
}

# ---------------------------------------------------------------------------
# Binary format definitions. These sizes and field orders mirror Resources.cpp
# and Hunt.h in the original Carnivores / Carnivores 2 / Ice Age sources.
# ---------------------------------------------------------------------------

CELL_SIZE_GAME_UNITS = 256
HEIGHT_SCALE_GAME_UNITS = 32
BLENDER_UNITS_PER_GAME_UNIT = 1.0 / 64.0
BLENDER_UNITS_PER_CELL = CELL_SIZE_GAME_UNITS * BLENDER_UNITS_PER_GAME_UNIT  # 4 Blender units
BLENDER_UNITS_PER_HEIGHT_STEP = HEIGHT_SCALE_GAME_UNITS * BLENDER_UNITS_PER_GAME_UNIT  # 0.5 Blender units
TEXTURE_SIZE = 128
TEXTURE_BYTES = TEXTURE_SIZE * TEXTURE_SIZE * 2
TEXTURE_MIN_FIXED = 62024
TEXTURE_MAX_FIXED = (128 << 16) - 62024
TEXTURE_FIXED_DENOMINATOR = 128 << 16
TEXTURE_UV_MIN = TEXTURE_MIN_FIXED / TEXTURE_FIXED_DENOMINATOR
TEXTURE_UV_MAX = TEXTURE_MAX_FIXED / TEXTURE_FIXED_DENOMINATOR


@dataclass(frozen=True)
class MapProfile:
    key: str
    label: str
    size: int
    texture_index_bytes: int
    fmap_bytes: int
    rsc_header_bytes: int
    lightmap_count: int
    reverse_flag: int
    water_flag: int
    sentinel_texture: int
    small_map_planes: bool
    object_height_plane: str
    object_anchor_base: int
    has_bmp_model_texture: bool
    water_object_placement: bool


PROFILE_C1 = MapProfile(
    key="CARNIVORES_1998",
    label="Carnivores (1998)",
    size=512,
    texture_index_bytes=1,
    fmap_bytes=1,
    rsc_header_bytes=24,
    lightmap_count=1,
    reverse_flag=0x40,
    water_flag=0x80,
    sentinel_texture=0xFF,
    small_map_planes=True,
    object_height_plane="HMap2",
    object_anchor_base=48,
    has_bmp_model_texture=False,
    water_object_placement=True,
)

PROFILE_C2 = MapProfile(
    key="CARNIVORES_2_ICE_AGE",
    label="Carnivores 2 / Ice Age",
    size=1024,
    texture_index_bytes=2,
    fmap_bytes=2,
    rsc_header_bytes=72,
    lightmap_count=3,
    reverse_flag=0x0010,
    water_flag=0x0080,
    sentinel_texture=0xFFFF,
    small_map_planes=False,
    object_height_plane="HMap",
    object_anchor_base=0,
    has_bmp_model_texture=True,
    water_object_placement=False,
)


@dataclass
class MapData:
    profile: MapProfile
    hmap: bytes
    tmap1: Sequence[int]
    tmap2: Sequence[int]
    omap: bytes
    fmap: Sequence[int]
    lmap: bytes
    hmap2: Optional[bytes]
    hmapo: bytes
    wmap: Optional[bytes]
    fogsmap: bytes
    ambmap: bytes
    day_night: int
    source_path: str
    warnings: List[str]

    @property
    def size(self) -> int:
        return self.profile.size


@dataclass
class RSCTextures:
    count: int
    textures: Tuple[bytes, ...]
    header_bytes: int
    source_path: str


@dataclass(frozen=True)
class RSCModelFace:
    vertices: Tuple[int, int, int]
    uvs: Tuple[Tuple[float, float], Tuple[float, float], Tuple[float, float]]
    flags: int


@dataclass(frozen=True)
class RSCEmbeddedObject:
    """A raw 48-byte TObj descriptor embedded in an RSC model record."""
    index: int
    name: str
    ox: float
    oy: float
    oz: float
    owner: int
    hide: int


@dataclass
class RSCModel:
    index: int
    name: str
    radius: int
    y_lo: int
    y_hi: int
    flags: int
    ground_radius: int
    vertices: Tuple[Tuple[float, float, float], ...]
    faces: Tuple[RSCModelFace, ...]
    texture: bytes
    texture_height: int
    bmp_texture: Optional[bytes] = None
    animation_skipped: bool = False
    child_objects: int = 0
    embedded_objects: Tuple[RSCEmbeddedObject, ...] = ()
    vertex_owners: Tuple[int, ...] = ()
    vertex_hides: Tuple[int, ...] = ()
    info_raw: bytes = b""


@dataclass(frozen=True)
class RSCFogEntity:
    fog_rgb: int
    y_begin: float
    mortal: int
    transparency: float
    fog_limit: float


@dataclass(frozen=True)
class RSCAmbientSound:
    payload: bytes
    random_data_raw: bytes
    random_sfx_count: int
    volume: int


@dataclass
class RSCArchive:
    textures: RSCTextures
    models: Tuple[RSCModel, ...]
    model_count_declared: int
    source_path: str
    warnings: List[str]
    sky_header_values: Tuple[int, ...] = ()
    sky_picture: bytes = b""
    sky_map: bytes = b""
    fog_entities: Tuple[RSCFogEntity, ...] = ()
    random_sound_payloads: Tuple[bytes, ...] = ()
    ambient_sounds: Tuple[RSCAmbientSound, ...] = ()
    model_data_end_offset: int = 0
    parsed_file_end_offset: int = 0


@dataclass(frozen=True)
class ObjectPlacement:
    model_index: int
    x: int
    y: int
    yaw_step: int
    yaw_degrees: int
    hmapo: int
    engine_y: float
    culled_by_engine: bool


def _expected_map_size(profile: MapProfile) -> int:
    n = profile.size
    cells = n * n
    if profile.small_map_planes:
        return cells * 8 + (n // 2) * (n // 2) * 2
    return (
        cells
        + cells * 2
        + cells * 2
        + cells
        + cells * 2
        + cells * 3
        + cells
        + cells
        + (n // 2) * (n // 2) * 2
    )


def detect_map_profile(map_size: int, requested: str = "AUTO") -> MapProfile:
    """Resolve the layout from the MAP size or an explicit UI selection."""
    requested = (requested or "AUTO").upper()
    if requested in ("CARNIVORES_1998", "C1", "1998"):
        profile = PROFILE_C1
    elif requested in ("CARNIVORES_2", "CARNIVORES_2_ICE_AGE", "ICE_AGE", "C2", "IA"):
        profile = PROFILE_C2
    elif requested == "AUTO":
        c1_expected = _expected_map_size(PROFILE_C1)
        c2_expected = _expected_map_size(PROFILE_C2)
        if map_size == c1_expected:
            profile = PROFILE_C1
        elif map_size in (c2_expected, c2_expected - 1):
            profile = PROFILE_C2
        else:
            raise ValueError(
                "Unrecognised MAP size: {:,} bytes. Expected {:,} bytes for "
                "Carnivores (1998), or {:,} bytes for Carnivores 2 / Ice Age."
                .format(map_size, c1_expected, c2_expected)
            )
    else:
        raise ValueError("Unknown engine selection: {}".format(requested))

    expected = _expected_map_size(profile)
    if map_size not in (expected, expected - 1 if profile is PROFILE_C2 else expected):
        raise ValueError(
            "The selected {} layout expects {:,} bytes, but the MAP file has {:,}."
            .format(profile.label, expected, map_size)
        )
    return profile


def _read_u16_array(raw: bytes) -> array:
    values = array("H")
    values.frombytes(raw)
    if sys.byteorder != "little":
        values.byteswap()
    return values


def parse_map_bytes(
    raw: bytes,
    source_path: str = "<memory>",
    engine: str = "AUTO",
    day_night: int = 1,
) -> MapData:
    """Parse a supported MAP file without importing Blender modules."""
    profile = detect_map_profile(len(raw), engine)
    expected = _expected_map_size(profile)
    warnings: List[str] = []
    if len(raw) == expected - 1:
        raw += b"\x00"
        warnings.append(
            "MAP is one byte shorter than the engine's field-size sum; the final "
            "AmbMap byte was padded with zero."
        )

    n = profile.size
    cells = n * n
    half_cells = (n // 2) * (n // 2)
    offset = 0

    def take(count: int, label: str) -> bytes:
        nonlocal offset
        end = offset + count
        if end > len(raw):
            raise ValueError("MAP ended while reading {} at offset 0x{:X}.".format(label, offset))
        result = raw[offset:end]
        offset = end
        return result

    def take_indices(label: str) -> Sequence[int]:
        count_bytes = cells * profile.texture_index_bytes
        block = take(count_bytes, label)
        if profile.texture_index_bytes == 1:
            return block
        return _read_u16_array(block)

    hmap = take(cells, "HMap")
    tmap1 = take_indices("TMap1")
    tmap2 = take_indices("TMap2")
    omap = take(cells, "OMap")

    fmap_raw = take(cells * profile.fmap_bytes, "FMap")
    fmap: Sequence[int] = fmap_raw if profile.fmap_bytes == 1 else _read_u16_array(fmap_raw)

    if profile.small_map_planes:
        lmap = take(cells, "LMap")
        hmap2 = take(cells, "HMap2")
        hmapo = take(cells, "HMapO")
        wmap = None
    else:
        if day_night not in (0, 1, 2):
            raise ValueError("day_night must be 0 (dawn), 1 (day), or 2 (night).")
        lightmaps = [take(cells, "LMap[{}]".format(i)) for i in range(3)]
        lmap = lightmaps[day_night]
        wmap = take(cells, "WMap")
        hmapo = take(cells, "HMapO")
        hmap2 = None

    fogsmap = take(half_cells, "FogsMap")
    ambmap = take(half_cells, "AmbMap")

    if offset != len(raw):
        warnings.append("{} trailing bytes were not consumed.".format(len(raw) - offset))

    return MapData(
        profile=profile,
        hmap=hmap,
        tmap1=tmap1,
        tmap2=tmap2,
        omap=omap,
        fmap=fmap,
        lmap=lmap,
        hmap2=hmap2,
        hmapo=hmapo,
        wmap=wmap,
        fogsmap=fogsmap,
        ambmap=ambmap,
        day_night=day_night,
        source_path=source_path,
        warnings=warnings,
    )


def parse_map_file(path: str, engine: str = "AUTO", day_night: int = 1) -> MapData:
    with open(path, "rb") as stream:
        raw = stream.read()
    return parse_map_bytes(raw, path, engine, day_night)


def parse_rsc_textures_bytes(
    raw: bytes,
    profile: MapProfile,
    source_path: str = "<memory>",
) -> RSCTextures:
    """Read the leading terrain-texture bank from an RSC file."""
    if len(raw) < 8 + profile.rsc_header_bytes:
        raise ValueError("RSC file is too short to contain its header.")
    texture_count, model_count = struct.unpack_from("<ii", raw, 0)
    max_textures = 256 if profile.small_map_planes else 1024
    if not (1 <= texture_count <= max_textures):
        raise ValueError("RSC texture count {} is outside the supported range.".format(texture_count))
    if not (0 <= model_count <= 256):
        raise ValueError("RSC model count {} is outside the supported range.".format(model_count))

    start = 8 + profile.rsc_header_bytes
    end = start + texture_count * TEXTURE_BYTES
    if end > len(raw):
        raise ValueError(
            "RSC does not contain the {} terrain textures declared in its header."
            .format(texture_count)
        )
    textures = tuple(
        raw[start + i * TEXTURE_BYTES:start + (i + 1) * TEXTURE_BYTES]
        for i in range(texture_count)
    )
    return RSCTextures(texture_count, textures, start, source_path)


def parse_rsc_textures_file(path: str, profile: MapProfile) -> RSCTextures:
    with open(path, "rb") as stream:
        raw = stream.read()
    return parse_rsc_textures_bytes(raw, profile, path)


def parse_prj_object_names(raw: bytes | str) -> Dict[int, str]:
    """Return zero-based RSC model indices mapped to ObjectNNN names in PRJ."""
    if isinstance(raw, bytes):
        text = raw.decode("utf-8-sig", errors="replace")
    else:
        text = raw.lstrip("\ufeff")
    names: Dict[int, str] = {}
    for line_number, line in enumerate(text.splitlines(), 1):
        line = line.strip()
        if not line or line.startswith((";", "#", "//")):
            continue
        match = re.match(r"^Object\s*(\d+)\s*=\s*(.*?)\s*$", line, re.IGNORECASE)
        if match:
            one_based = int(match.group(1))
            name = match.group(2).strip().strip('"')
            if one_based < 1:
                raise ValueError("PRJ Object index must start at 001 (line {}).".format(line_number))
            if not name:
                raise ValueError("PRJ Object{:03d} has an empty name.".format(one_based))
            zero_based = one_based - 1
            if zero_based in names:
                raise ValueError("PRJ contains duplicate Object{:03d} entries.".format(one_based))
            names[zero_based] = name
    if names:
        expected = set(range(max(names) + 1))
        missing = sorted(expected.difference(names))
        if missing:
            raise ValueError("PRJ object names are not sequential; missing Object{:03d}.".format(missing[0] + 1))
    return names


def find_sibling_prj(map_path: str) -> str:
    directory = os.path.dirname(os.path.abspath(map_path)) or os.curdir
    stem = os.path.splitext(os.path.basename(map_path))[0]
    wanted = (stem + ".prj").casefold()
    try:
        for filename in os.listdir(directory):
            if filename.casefold() == wanted:
                candidate = os.path.join(directory, filename)
                if os.path.isfile(candidate):
                    return candidate
    except OSError:
        pass
    return os.path.join(directory, stem + ".prj")


def _read_rsc_block(raw: bytes, offset: int, size: int, label: str) -> Tuple[bytes, int]:
    if size < 0 or offset < 0 or offset + size > len(raw):
        raise ValueError(
            "RSC ended while reading {} (offset 0x{:X}, size {}).".format(label, offset, size)
        )
    return raw[offset:offset + size], offset + size


def parse_rsc_archive_bytes(
    raw: bytes,
    profile: MapProfile,
    source_path: str = "<memory>",
    prj_names: Optional[Dict[int, str]] = None,
) -> RSCArchive:
    """Parse terrain textures and static RSC models in engine record order."""
    if len(raw) < 8 + profile.rsc_header_bytes:
        raise ValueError("RSC file is too short to contain its header.")
    texture_count, model_count = struct.unpack_from("<ii", raw, 0)
    texture_bank = parse_rsc_textures_bytes(raw, profile, source_path)
    names = prj_names or {}
    warnings: List[str] = []
    if prj_names is not None and len(prj_names) != model_count:
        warnings.append(
            "PRJ names {} objects while RSC declares {} models; missing names use generated labels."
            .format(len(prj_names), model_count)
        )

    offset = texture_bank.header_bytes + texture_count * TEXTURE_BYTES
    models: List[RSCModel] = []
    face_struct = struct.Struct("<9iHHiii12s")
    vertex_struct = struct.Struct("<fffhh")
    max_vertices = 1024
    max_faces = 1024

    for model_index in range(model_count):
        info, offset = _read_rsc_block(raw, offset, 64, "Object[{}].TObjInfo".format(model_index))
        info_ints = struct.unpack_from("<9i", info, 0)
        radius, y_lo, y_hi = info_ints[0], info_ints[1], info_ints[2]
        object_flags = info_ints[7] & 0xFFFFFFFF
        ground_radius = info_ints[8]

        model_header, offset = _read_rsc_block(raw, offset, 16, "Object[{}].TModel header".format(model_index))
        vertex_count, face_count, child_count, texture_bytes = struct.unpack("<4i", model_header)
        if not (0 <= vertex_count <= max_vertices):
            raise ValueError("RSC model {} has invalid vertex count {}.".format(model_index, vertex_count))
        if not (0 <= face_count <= max_faces):
            raise ValueError("RSC model {} has invalid face count {}.".format(model_index, face_count))
        if not (0 <= child_count <= 1024):
            raise ValueError("RSC model {} has invalid embedded-object count {}.".format(model_index, child_count))
        if not (0 <= texture_bytes <= 131072) or texture_bytes % 512:
            raise ValueError(
                "RSC model {} texture must be a 256-wide RGB555 image whose byte count "
                "is a multiple of 512 and no greater than 131072; got {}."
                .format(model_index, texture_bytes)
            )
        if face_count and vertex_count < 3:
            raise ValueError("RSC model {} has faces but fewer than three vertices.".format(model_index))

        faces_raw, offset = _read_rsc_block(
            raw, offset, face_count * face_struct.size, "Object[{}].faces".format(model_index)
        )
        vertices_raw, offset = _read_rsc_block(
            raw, offset, vertex_count * vertex_struct.size, "Object[{}].vertices".format(model_index)
        )
        children_raw, offset = _read_rsc_block(
            raw, offset, child_count * 48, "Object[{}].embedded objects".format(model_index)
        )
        child_struct = struct.Struct("<32sfffhh")
        embedded_objects: List[RSCEmbeddedObject] = []
        for child_index in range(child_count):
            child_values = child_struct.unpack_from(children_raw, child_index * child_struct.size)
            child_name = child_values[0].split(b"\x00", 1)[0].decode("latin-1", errors="replace")
            embedded_objects.append(
                RSCEmbeddedObject(
                    index=child_index,
                    name=child_name,
                    ox=float(child_values[1]),
                    oy=float(child_values[2]),
                    oz=float(child_values[3]),
                    owner=int(child_values[4]),
                    hide=int(child_values[5]),
                )
            )
        texture_raw, offset = _read_rsc_block(
            raw, offset, texture_bytes, "Object[{}].texture".format(model_index)
        )

        texture_height = texture_bytes // 512
        if texture_bytes and texture_height < 1:
            raise ValueError("RSC model {} texture is smaller than one 256-pixel row.".format(model_index))

        parsed_vertices: List[Tuple[float, float, float]] = []
        vertex_owners: List[int] = []
        vertex_hides: List[int] = []
        for i in range(vertex_count):
            x, y, z, owner, hide = vertex_struct.unpack_from(vertices_raw, i * vertex_struct.size)
            if not (math.isfinite(x) and math.isfinite(y) and math.isfinite(z)):
                raise ValueError("RSC model {} vertex {} contains a non-finite coordinate.".format(model_index, i))
            parsed_vertices.append((x * 2.0, y * 2.0, z * -2.0))
            vertex_owners.append(int(owner))
            vertex_hides.append(int(hide))

        parsed_faces: List[RSCModelFace] = []
        for i in range(face_count):
            values = face_struct.unpack_from(faces_raw, i * face_struct.size)
            v1, v2, v3 = values[0:3]
            if any(v < 0 or v >= vertex_count for v in (v1, v2, v3)):
                raise ValueError(
                    "RSC model {} face {} references a vertex outside its vertex array."
                    .format(model_index, i)
                )
            uv_values = values[3:9]
            uvs = (
                (float(uv_values[0]), float(uv_values[3])),
                (float(uv_values[1]), float(uv_values[4])),
                (float(uv_values[2]), float(uv_values[5])),
            )
            face_flags = int(values[9])
            if not (face_flags & 0x0001):
                face_flags |= 0x0080
            parsed_faces.append(RSCModelFace((v1, v2, v3), uvs, face_flags))

        parsed_faces.sort(key=lambda face: bool(face.flags & (0x0004 | 0x0008)))

        bmp_texture = None
        if profile.has_bmp_model_texture:
            bmp_texture, offset = _read_rsc_block(
                raw, offset, TEXTURE_BYTES, "Object[{}].billboard texture".format(model_index)
            )

        animated = bool(object_flags & 0x80000000)
        if animated:
            animation_header, offset = _read_rsc_block(
                raw, offset, 16, "Object[{}].animation header".format(model_index)
            )
            _stored_vertex_count, animation_vertex_count, _ani_kps, frame_count = struct.unpack(
                "<4i", animation_header
            )
            frame_count += 1
            if animation_vertex_count < 0 or animation_vertex_count > max_vertices or frame_count < 0 or frame_count > 10000:
                raise ValueError("RSC model {} has an invalid animation header.".format(model_index))
            animation_bytes = animation_vertex_count * frame_count * 6
            _, offset = _read_rsc_block(
                raw, offset, animation_bytes, "Object[{}].animation frames".format(model_index)
            )

        model_name = names.get(model_index, "Object_{:03d}".format(model_index + 1))
        models.append(
            RSCModel(
                index=model_index,
                name=model_name,
                radius=radius * 2,
                y_lo=y_lo * 2,
                y_hi=y_hi * 2,
                flags=object_flags,
                ground_radius=ground_radius,
                vertices=tuple(parsed_vertices),
                faces=tuple(parsed_faces),
                texture=texture_raw,
                texture_height=texture_height,
                bmp_texture=bmp_texture,
                animation_skipped=animated,
                child_objects=child_count,
                embedded_objects=tuple(embedded_objects),
                vertex_owners=tuple(vertex_owners),
                vertex_hides=tuple(vertex_hides),
                info_raw=info,
            )
        )

    model_data_end_offset = offset
    sky_header_values: Tuple[int, ...] = ()
    sky_picture = b""
    sky_map = b""
    fog_entities: Tuple[RSCFogEntity, ...] = ()
    random_sound_payloads: Tuple[bytes, ...] = ()
    ambient_sounds: Tuple[RSCAmbientSound, ...] = ()

    if profile.small_map_planes:
        sky_header_values = tuple(struct.unpack_from("<6i", raw, 8))
        sky_picture, offset = _read_rsc_block(raw, offset, 256 * 256 * 2, "SkyPic")
        sky_map, offset = _read_rsc_block(raw, offset, 128 * 128, "SkyMap")

        fog_count_raw, offset = _read_rsc_block(raw, offset, 4, "FogCount")
        fog_count = struct.unpack("<i", fog_count_raw)[0]
        if not (0 <= fog_count <= 255):
            raise ValueError("RSC has an invalid fog entity count: {}.".format(fog_count))
        fog_raw, offset = _read_rsc_block(raw, offset, fog_count * 20, "FogEntities")
        fog_struct = struct.Struct("<ififf")
        parsed_fogs = []
        for index in range(fog_count):
            fog_values = fog_struct.unpack_from(fog_raw, index * fog_struct.size)
            parsed_fogs.append(
                RSCFogEntity(
                    fog_rgb=int(fog_values[0]),
                    y_begin=float(fog_values[1]),
                    mortal=int(fog_values[2]),
                    transparency=float(fog_values[3]),
                    fog_limit=float(fog_values[4]),
                )
            )
        fog_entities = tuple(parsed_fogs)

        random_count_raw, offset = _read_rsc_block(raw, offset, 4, "RandomSoundCount")
        random_count = struct.unpack("<i", random_count_raw)[0]
        if not (0 <= random_count <= 255):
            raise ValueError("RSC has an invalid random sound count: {}.".format(random_count))
        random_payloads = []
        for index in range(random_count):
            length_raw, offset = _read_rsc_block(raw, offset, 4, "RandomSound[{}].length".format(index))
            length = struct.unpack("<i", length_raw)[0]
            if not (0 <= length <= len(raw) - offset):
                raise ValueError("RSC random sound {} has an invalid payload length {}.".format(index, length))
            payload, offset = _read_rsc_block(raw, offset, length, "RandomSound[{}].payload".format(index))
            random_payloads.append(payload)
        random_sound_payloads = tuple(random_payloads)

        ambient_count_raw, offset = _read_rsc_block(raw, offset, 4, "AmbientSoundCount")
        ambient_count = struct.unpack("<i", ambient_count_raw)[0]
        if not (0 <= ambient_count <= 255):
            raise ValueError("RSC has an invalid ambient sound count: {}.".format(ambient_count))
        ambient_records = []
        for index in range(ambient_count):
            length_raw, offset = _read_rsc_block(raw, offset, 4, "AmbientSound[{}].length".format(index))
            length = struct.unpack("<i", length_raw)[0]
            if not (0 <= length <= len(raw) - offset):
                raise ValueError("RSC ambient sound {} has an invalid payload length {}.".format(index, length))
            payload, offset = _read_rsc_block(raw, offset, length, "AmbientSound[{}].payload".format(index))
            random_data_raw, offset = _read_rsc_block(
                raw, offset, 16 * 16, "AmbientSound[{}].random data".format(index)
            )
            counts_raw, offset = _read_rsc_block(raw, offset, 8, "AmbientSound[{}].counts".format(index))
            random_sfx_count, volume = struct.unpack("<ii", counts_raw)
            ambient_records.append(
                RSCAmbientSound(
                    payload=payload,
                    random_data_raw=random_data_raw,
                    random_sfx_count=int(random_sfx_count),
                    volume=int(volume),
                )
            )
        ambient_sounds = tuple(ambient_records)

        if offset != len(raw):
            warnings.append("{} trailing RSC bytes remain after parsing the C1 resource tail.".format(len(raw) - offset))
    else:
        offset = model_data_end_offset

    return RSCArchive(
        texture_bank,
        tuple(models),
        model_count,
        source_path,
        warnings,
        sky_header_values,
        sky_picture,
        sky_map,
        fog_entities,
        random_sound_payloads,
        ambient_sounds,
        model_data_end_offset,
        offset,
    )


def parse_rsc_archive_file(path: str, profile: MapProfile, prj_path: str = "") -> RSCArchive:
    with open(path, "rb") as stream:
        raw = stream.read()
    prj_names: Optional[Dict[int, str]] = None
    if prj_path and os.path.isfile(prj_path):
        with open(prj_path, "rb") as stream:
            prj_names = parse_prj_object_names(stream.read())
    return parse_rsc_archive_bytes(raw, profile, path, prj_names)


def _land_height_game_units(map_data: MapData, x_game: float, y_game: float) -> float:
    """Match Game.cpp GetLandH() interpolation over the FMap-selected diagonal."""
    n = map_data.size
    ix = int(x_game)
    iy = int(y_game)
    cx = int(ix / CELL_SIZE_GAME_UNITS)
    cy = int(iy / CELL_SIZE_GAME_UNITS)
    if not (0 <= cx < n - 1 and 0 <= cy < n - 1):
        raise ValueError("Object ground sample ({}, {}) lies outside the MAP height grid.".format(x_game, y_game))
    dx = ix - cx * CELL_SIZE_GAME_UNITS
    dy = iy - cy * CELL_SIZE_GAME_UNITS

    plane = map_data.hmap2 if map_data.profile.object_height_plane == "HMap2" else map_data.hmap
    if plane is None:
        plane = map_data.hmap
    h1 = int(plane[cy * n + cx])
    h2 = int(plane[cy * n + cx + 1])
    h3 = int(plane[(cy + 1) * n + cx + 1])
    h4 = int(plane[(cy + 1) * n + cx])

    reverse = bool(int(map_data.fmap[cy * n + cx]) & map_data.profile.reverse_flag)
    if reverse:
        if CELL_SIZE_GAME_UNITS - dx > dy:
            h3 = h2 + h4 - h1
        else:
            h1 = h2 + h4 - h3
    else:
        if dx > dy:
            h4 = h1 + h3 - h2
        else:
            h2 = h1 + h3 - h4

    scale = float(CELL_SIZE_GAME_UNITS)
    interpolated = (
        (h1 * (scale - dx) + h2 * dx) * (scale - dy)
        + (h4 * (scale - dx) + h3 * dx) * dy
    ) / (scale * scale)
    if map_data.profile.object_height_plane == "HMap2":
        return (interpolated - 48.0) * HEIGHT_SCALE_GAME_UNITS
    return interpolated * HEIGHT_SCALE_GAME_UNITS


def compute_object_placements(
    map_data: MapData,
    models: Sequence[RSCModel],
    engine_culling: bool = True,
) -> Tuple[List[ObjectPlacement], Dict[str, int]]:
    """Resolve OMap placements with CreateTMap(), ProcessMap() and FMap yaw rules."""
    n = map_data.size
    terrain_cells = n - 1
    counts = {
        "omap_cells": 0,
        "landing_markers": 0,
        "invalid_model_indices": 0,
        "culled_by_engine": 0,
        "placed": 0,
    }
    placements: List[ObjectPlacement] = []
    model_count = len(models)
    of_place_water = 0x00000001
    of_place_ground = 0x00000002
    of_place_user = 0x00000004

    for y in range(terrain_cells):
        row = y * n
        for x in range(terrain_cells):
            i = row + x
            model_index = int(map_data.omap[i])
            if model_index == 254:
                counts["landing_markers"] += 1
                continue
            if model_index == 255:
                continue
            counts["omap_cells"] += 1
            if model_index >= model_count:
                counts["invalid_model_indices"] += 1
                continue

            model = models[model_index]
            flags = model.flags
            base = map_data.profile.object_anchor_base
            hmapo = int(map_data.hmapo[i])
            if map_data.profile.small_map_planes:
                if flags & of_place_user:
                    hmapo += 48
                if flags & of_place_ground:
                    cx = x * CELL_SIZE_GAME_UNITS + CELL_SIZE_GAME_UNITS / 2.0
                    cy = y * CELL_SIZE_GAME_UNITS + CELL_SIZE_GAME_UNITS / 2.0
                    hr = _land_height_game_units(map_data, cx, cy)
                    radius = float(model.ground_radius)
                    for sx, sy in ((radius, 0), (-radius, 0), (0, radius), (0, -radius)):
                        sample = _land_height_game_units(map_data, cx + sx, cy + sy)
                        if sample < hr:
                            hr = sample
                    hr += 15.0
                    hmapo = int(hr / HEIGHT_SCALE_GAME_UNITS + 48.0)
                if flags & of_place_water:
                    if map_data.fmap[i] & map_data.profile.reverse_flag:
                        avg = (int(map_data.hmap[row + x + 1]) + int(map_data.hmap[(y + 1) * n + x])) // 2
                    else:
                        avg = (int(map_data.hmap[row + x]) + int(map_data.hmap[(y + 1) * n + x + 1])) // 2
                    hmapo = avg + 48
            else:
                if flags & of_place_ground:
                    cx = x * CELL_SIZE_GAME_UNITS + CELL_SIZE_GAME_UNITS / 2.0
                    cy = y * CELL_SIZE_GAME_UNITS + CELL_SIZE_GAME_UNITS / 2.0
                    hr = _land_height_game_units(map_data, cx, cy)
                    radius = float(model.ground_radius)
                    for sx, sy in ((radius, 0), (-radius, 0), (0, radius), (0, -radius)):
                        sample = _land_height_game_units(map_data, cx + sx, cy + sy)
                        if sample < hr:
                            hr = sample
                    hr += 15.0
                    hmapo = int(hr / HEIGHT_SCALE_GAME_UNITS)

            engine_y = (hmapo - base) * HEIGHT_SCALE_GAME_UNITS
            yaw_step = (int(map_data.fmap[i]) >> 2) & 7
            yaw_degrees = yaw_step * 45

            culled = False
            if engine_culling:
                ground_avg = (int(map_data.hmap[row + x]) + int(map_data.hmap[(y + 1) * n + x + 1])) // 2
                ground_top = ground_avg * HEIGHT_SCALE_GAME_UNITS
                if engine_y + model.y_hi < ground_top:
                    culled = True
                    counts["culled_by_engine"] += 1

            placements.append(
                ObjectPlacement(
                    model_index=model_index,
                    x=x,
                    y=y,
                    yaw_step=yaw_step,
                    yaw_degrees=yaw_degrees,
                    hmapo=hmapo,
                    engine_y=engine_y,
                    culled_by_engine=culled,
                )
            )
            if not culled:
                counts["placed"] += 1

    return placements, counts


def find_sibling_rsc(map_path: str) -> str:
    """Find a same-stem RSC beside a MAP, without assuming extension case."""
    directory = os.path.dirname(os.path.abspath(map_path)) or os.curdir
    stem = os.path.splitext(os.path.basename(map_path))[0]
    wanted = (stem + ".rsc").casefold()
    try:
        for filename in os.listdir(directory):
            if filename.casefold() == wanted:
                candidate = os.path.join(directory, filename)
                if os.path.isfile(candidate):
                    return candidate
    except OSError:
        pass
    return os.path.join(directory, stem + ".rsc")


def normalize_texture_index(index: int, profile: MapProfile) -> int:
    if index == profile.sentinel_texture:
        return 1
    return int(index)


TEXTURE_CORNER_UVS: Tuple[Tuple[Tuple[float, float], ...], ...] = (
    ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
    ((0.0, 1.0), (0.0, 0.0), (1.0, 0.0), (1.0, 1.0)),
    ((1.0, 1.0), (0.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
    ((1.0, 0.0), (1.0, 1.0), (0.0, 1.0), (0.0, 0.0)),
)

# Renderer parity note: source-ordered UVs transcribed from the original
# Carnivores/RenderSoft.cpp DrawTPlane() and cross-checked against
# DrawTPlaneClip(). SECONT=False is TMap1 (layer 1); SECONT=True is
# TMap2 (layer 2). v0.2.5 changes only the third vertex U in the
# (ReverseOn=True, TMap1, TDirection=2) case from TCMIN to TCMAX.
ENGINE_TRIANGLE_UVS: Dict[Tuple[bool, int], Tuple[Tuple[Tuple[float, float], ...], ...]] = {
    (False, 1): (
        ((0.0, 0.0), (1.0, 0.0), (1.0, 1.0)),
        ((0.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 1.0), (0.0, 1.0), (0.0, 0.0)),
        ((1.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
    ),
    (False, 2): (
        ((0.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
        ((0.0, 1.0), (1.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 0.0), (0.0, 1.0), (0.0, 0.0)),
    ),
    (True, 1): (
        ((0.0, 0.0), (1.0, 0.0), (0.0, 1.0)),
        ((0.0, 1.0), (0.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 1.0), (1.0, 0.0)),
        ((1.0, 0.0), (1.0, 1.0), (0.0, 0.0)),
    ),
    (True, 2): (
        ((0.0, 1.0), (1.0, 0.0), (1.0, 1.0)),
        ((1.0, 1.0), (0.0, 0.0), (1.0, 0.0)),
        ((1.0, 0.0), (0.0, 1.0), (0.0, 0.0)),
        ((0.0, 0.0), (1.0, 1.0), (0.0, 1.0)),
    ),
}


def engine_triangle_uvs(reverse: bool, texture_layer: int, direction: int):
    """Return the three UVs in the exact vertex order used by DrawTPlane()."""
    if texture_layer not in (1, 2):
        raise ValueError("texture_layer must be 1 (TMap1) or 2 (TMap2).")
    if direction not in (0, 1, 2, 3):
        raise ValueError("FMap TDirection must be in the range 0..3.")
    return ENGINE_TRIANGLE_UVS[(bool(reverse), int(texture_layer))][int(direction)]


def cell_triangle_corners(reverse: bool) -> Tuple[Tuple[int, int, int], Tuple[int, int, int]]:
    """Return the engine's two triangles in A/B/C/D corner indices."""
    if reverse:
        return ((0, 1, 3), (3, 1, 2))
    return ((0, 1, 2), (0, 2, 3))


def _decode_555(word: int) -> Tuple[float, float, float, float]:
    """Decode the engine's HiColor(R,G,B) 5:5:5 texture word."""
    blue5 = word & 0x1F
    green5 = (word >> 5) & 0x1F
    red5 = (word >> 10) & 0x1F
    red = (red5 * 255 + 15) // 31
    green = (green5 * 255 + 15) // 31
    blue = (blue5 * 255 + 15) // 31
    return red / 255.0, green / 255.0, blue / 255.0, 1.0


def _texture_words(texture: bytes) -> array:
    return _read_u16_array(texture)


# ---------------------------------------------------------------------------
# Blender integration.
# ---------------------------------------------------------------------------

try:
    import bpy  # type: ignore
    from bpy.props import BoolProperty, EnumProperty, FloatProperty, IntProperty, StringProperty  # type: ignore
    from bpy_extras.io_utils import ImportHelper  # type: ignore
except ImportError:  # pragma: no cover
    bpy = None  # type: ignore


def _create_texture_atlas(rsc: RSCTextures, columns: int = 8, padding: int = 2):
    if bpy is None:
        raise RuntimeError("Texture atlas creation requires Blender.")

    rows = int(math.ceil(rsc.count / float(columns)))
    tile_pitch = TEXTURE_SIZE + padding * 2
    width = columns * tile_pitch
    height = rows * tile_pitch
    image = bpy.data.images.new(
        "Carnivores_Terrain_Atlas_Imporve5",
        width=width,
        height=height,
        alpha=False,
        float_buffer=False,
    )
    image.colorspace_settings.name = "sRGB"

    pixels = array("f", [0.0]) * (width * height * 4)

    def set_pixel(x: int, y: int, rgba: Tuple[float, float, float, float]) -> None:
        i = (y * width + x) * 4
        pixels[i] = rgba[0]
        pixels[i + 1] = rgba[1]
        pixels[i + 2] = rgba[2]
        pixels[i + 3] = rgba[3]

    for texture_index, raw_texture in enumerate(rsc.textures):
        words = _texture_words(raw_texture)
        words = array("H", (1 if int(word) == 0 else int(word) for word in words))
        col = texture_index % columns
        row = texture_index // columns
        base_x = col * tile_pitch + padding
        base_y = row * tile_pitch + padding

        # Flip texture row order so top row (ty=0) aligns with Blender's
        # bottom-up image coordinates (y=0 at bottom).
        decoded_rows: List[List[Tuple[float, float, float, float]]] = []
        for ty in range(TEXTURE_SIZE):
            src_y = (TEXTURE_SIZE - 1) - ty
            decoded_rows.append([_decode_555(words[src_y * TEXTURE_SIZE + tx]) for tx in range(TEXTURE_SIZE)])

        for ty, row_pixels in enumerate(decoded_rows):
            for tx, rgba in enumerate(row_pixels):
                set_pixel(base_x + tx, base_y + ty, rgba)

        for ty in range(TEXTURE_SIZE):
            left = decoded_rows[ty][0]
            right = decoded_rows[ty][-1]
            for pad_x in range(padding):
                set_pixel(base_x - 1 - pad_x, base_y + ty, left)
                set_pixel(base_x + TEXTURE_SIZE + pad_x, base_y + ty, right)
        for tx in range(-padding, TEXTURE_SIZE + padding):
            sx = min(TEXTURE_SIZE - 1, max(0, tx))
            bottom = decoded_rows[0][sx]
            top = decoded_rows[-1][sx]
            for pad_y in range(padding):
                set_pixel(base_x + tx, base_y - 1 - pad_y, bottom)
                set_pixel(base_x + tx, base_y + TEXTURE_SIZE + pad_y, top)

    image.pixels.foreach_set(pixels)
    image.update()
    image.pack()
    return image, columns, rows, padding, tile_pitch


def _atlas_uv(
    texture_index: int,
    local_uv: Tuple[float, float],
    atlas_width: int,
    atlas_height: int,
    columns: int,
    padding: int,
    tile_pitch: int,
) -> Tuple[float, float]:
    col = texture_index % columns
    row = texture_index // columns
    local_u = TEXTURE_UV_MIN + local_uv[0] * (TEXTURE_UV_MAX - TEXTURE_UV_MIN)
    # Flip local V to match top-to-bottom row order in Blender's UV space.
    flipped_v = 1.0 - local_uv[1]
    local_v = TEXTURE_UV_MIN + flipped_v * (TEXTURE_UV_MAX - TEXTURE_UV_MIN)
    px = col * tile_pitch + padding + local_u * (TEXTURE_SIZE - 1)
    py = row * tile_pitch + padding + local_v * (TEXTURE_SIZE - 1)
    return (px + 0.5) / atlas_width, (py + 0.5) / atlas_height


def _create_terrain_material(image):
    material = bpy.data.materials.new("Carnivores_Terrain_Material_Imporve5")
    material.use_nodes = True
    material.diffuse_color = (0.65, 0.65, 0.65, 1.0)
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    nodes.clear()

    output = nodes.new("ShaderNodeOutputMaterial")
    output.location = (520, 40)
    shader = nodes.new("ShaderNodeBsdfPrincipled")
    shader.location = (240, 40)
    shader.inputs["Roughness"].default_value = 1.0
    texture = nodes.new("ShaderNodeTexImage")
    texture.location = (-40, 80)
    texture.image = image
    texture.interpolation = "Closest"
    texture.extension = "EXTEND"
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "CarnivoresUV"
    uv.location = (-260, 80)
    links.new(uv.outputs["UV"], texture.inputs["Vector"])
    links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    links.new(shader.outputs["BSDF"], output.inputs["Surface"])
    return material


def _create_model_image(model: RSCModel):
    if bpy is None:
        raise RuntimeError("Model image creation requires Blender.")
    width = 256
    height = model.texture_height
    if not model.texture or height < 1 or len(model.texture) != width * height * 2:
        return None
    image = bpy.data.images.new(
        "{}__Texture_Imporve5".format(model.name),
        width=width,
        height=height,
        alpha=True,
        float_buffer=False,
    )
    image.colorspace_settings.name = "sRGB"
    words = _texture_words(model.texture)
    pixels = array("f")
    for ty in range(height):
        src_y = (height - 1) - ty
        for tx in range(width):
            word = int(words[src_y * width + tx])
            rgba = _decode_555(word)
            pixels.extend((rgba[0], rgba[1], rgba[2], 0.0 if word == 0 else 1.0))
    image.pixels.foreach_set(pixels)
    image.update()
    image.pack()
    return image


def _create_model_material(model: RSCModel, image, face_flags: int = 0):
    material = bpy.data.materials.new("{}__Material_F{:04X}_Imporve5".format(model.name, face_flags & 0xFFFF))
    material.use_nodes = True
    material.diffuse_color = (0.65, 0.65, 0.65, 1.0)
    material.use_backface_culling = not bool(face_flags & 0x0001)
    if image is None:
        return material
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    output.location = (520, 40)
    shader = nodes.new("ShaderNodeBsdfPrincipled")
    shader.location = (240, 40)
    shader.inputs["Roughness"].default_value = 1.0
    texture = nodes.new("ShaderNodeTexImage")
    texture.location = (-40, 80)
    texture.image = image
    texture.interpolation = "Closest"
    texture.extension = "REPEAT"
    uv = nodes.new("ShaderNodeUVMap")
    uv.uv_map = "CarnivoresModelUV"
    uv.location = (-260, 80)
    links.new(uv.outputs["UV"], texture.inputs["Vector"])
    links.new(texture.outputs["Color"], shader.inputs["Base Color"])

    alpha_key = bool(face_flags & 0x0004)
    half_transparent = bool(face_flags & 0x0008)
    if alpha_key or half_transparent:
        alpha_output = texture.outputs.get("Alpha")
        if half_transparent:
            multiply = nodes.new("ShaderNodeMath")
            multiply.operation = "MULTIPLY"
            multiply.inputs[1].default_value = 0.5
            links.new(alpha_output, multiply.inputs[0])
            links.new(multiply.outputs[0], shader.inputs["Alpha"])
        else:
            links.new(alpha_output, shader.inputs["Alpha"])

        if hasattr(material, "surface_render_method"):
            material.surface_render_method = "DITHERED"
        elif hasattr(material, "blend_method"):
            material.blend_method = "CLIP" if alpha_key and not half_transparent else "BLEND"
            if hasattr(material, "alpha_threshold"):
                material.alpha_threshold = 0.5
    links.new(shader.outputs["BSDF"], output.inputs["Surface"])
    return material


def model_vertex_to_blender(
    vertex: Tuple[float, float, float],
    game_unit_scale: float,
    vertical_scale: float = 1.0,
) -> Tuple[float, float, float]:
    """Convert a LoadModel()-transformed engine vertex into Blender Z-up units."""
    x, y, z = vertex
    return (
        x * game_unit_scale,
        z * game_unit_scale,
        y * game_unit_scale * vertical_scale,
    )


def blender_z_rotation_for_engine_yaw(yaw_degrees: int) -> float:
    """RenderModel() yaw expressed as Blender's Z-axis Euler rotation."""
    return math.radians(yaw_degrees)


def _create_model_mesh(model: RSCModel, game_unit_scale: float, vertical_scale: float):
    if bpy is None:
        raise RuntimeError("Model mesh creation requires Blender.")
    vertices = [
        model_vertex_to_blender(vertex, game_unit_scale, vertical_scale)
        for vertex in model.vertices
    ]
    faces = []
    for face in model.faces:
        faces.append((face.vertices[0], face.vertices[1], face.vertices[2]))
    mesh = bpy.data.meshes.new("{}__Mesh_Imporve5".format(model.name))
    mesh.from_pydata(vertices, [], faces)
    mesh.update(calc_edges=True)
    if model.faces:
        uv_layer = mesh.uv_layers.new(name="CarnivoresModelUV")
        for polygon, face in zip(mesh.polygons, model.faces):
            ordered_uvs = (face.uvs[0], face.uvs[1], face.uvs[2])
            for loop_index, uv in zip(polygon.loop_indices, ordered_uvs):
                u = (uv[0] + 0.5) / 256.0
                v = 1.0 - ((uv[1] + 0.5) / max(1.0, float(model.texture_height)))
                uv_layer.data[loop_index].uv = (u, v)
        try:
            flags_attr = mesh.attributes.new("game_face_flags", "INT", "FACE")
            for i, face in enumerate(model.faces):
                flags_attr.data[i].value = face.flags
            owner_attr = mesh.attributes.new("rsc_vertex_owner", "INT", "POINT")
            hide_attr = mesh.attributes.new("rsc_vertex_hide", "INT", "POINT")
            for i in range(len(mesh.vertices)):
                if i < len(model.vertex_owners):
                    owner_attr.data[i].value = model.vertex_owners[i]
                if i < len(model.vertex_hides):
                    hide_attr.data[i].value = model.vertex_hides[i]
        except Exception:
            pass
    image = _create_model_image(model)
    flag_classes = sorted({int(face.flags) & (0x0001 | 0x0004 | 0x0008 | 0x0080) for face in model.faces}) or [0]
    material_index = {}
    for face_flags in flag_classes:
        material = _create_model_material(model, image, face_flags)
        material_index[face_flags] = len(mesh.materials)
        mesh.materials.append(material)
    for polygon, face in zip(mesh.polygons, model.faces):
        polygon.material_index = material_index[int(face.flags) & (0x0001 | 0x0004 | 0x0008 | 0x0080)]
    return mesh, image


def _build_object_placements(
    root_collection,
    map_data: MapData,
    models: Sequence[RSCModel],
    world_scale: float,
    vertical_scale: float,
    engine_culling: bool,
):
    placements, stats = compute_object_placements(map_data, models, engine_culling)
    models_collection = _new_collection(root_collection, "Object Models (source meshes)")
    placements_collection = _new_collection(root_collection, "Object Placements")
    game_unit_scale = (BLENDER_UNITS_PER_CELL * world_scale) / CELL_SIZE_GAME_UNITS
    cell_size = BLENDER_UNITS_PER_CELL * world_scale
    max_y = (map_data.size - 1) * cell_size

    mesh_by_index = {}
    for model in models:
        mesh, image = _create_model_mesh(model, game_unit_scale, vertical_scale)
        mesh_by_index[model.index] = mesh
        prototype = bpy.data.objects.new("{}_MeshSource_Imporve5".format(model.name), mesh)
        models_collection.objects.link(prototype)
        prototype.hide_viewport = True
        prototype.hide_render = True
        prototype.hide_select = True
        prototype["game_model_index"] = model.index
        prototype["game_model_name"] = model.name
        prototype["game_vertex_count"] = len(model.vertices)
        prototype["game_face_count"] = len(model.faces)
        prototype["game_model_flags"] = int(model.flags)
        prototype["game_model_radius"] = int(model.radius)
        prototype["game_model_ylo"] = int(model.y_lo)
        prototype["game_model_yhi"] = int(model.y_hi)
        prototype["game_ground_radius"] = int(model.ground_radius)
        prototype["game_embedded_object_count"] = int(model.child_objects)
        prototype["game_animation_data_skipped"] = bool(model.animation_skipped)
        if image is not None:
            prototype["game_texture_width"] = 256
            prototype["game_texture_height"] = model.texture_height

    collections_by_model = {}
    for placement in placements:
        if placement.culled_by_engine and engine_culling:
            continue
        model = models[placement.model_index]
        collection = collections_by_model.get(placement.model_index)
        if collection is None:
            collection = _new_collection(placements_collection, model.name)
            collections_by_model[placement.model_index] = collection
        obj_name = "{}__x{:03d}_y{:03d}_Imporve5".format(model.name, placement.x, placement.y)
        obj = bpy.data.objects.new(obj_name, mesh_by_index[placement.model_index])
        collection.objects.link(obj)
        obj.location = (
            (placement.x + 0.5) * cell_size,
            max_y - ((placement.y + 0.5) * cell_size),
            placement.engine_y * game_unit_scale * vertical_scale,
        )
        obj.rotation_euler[2] = blender_z_rotation_for_engine_yaw(placement.yaw_degrees)
        obj["game_model_index"] = placement.model_index
        obj["game_model_name"] = model.name
        obj["game_map_x"] = placement.x
        obj["game_map_y"] = placement.y
        obj["game_yaw_degrees"] = placement.yaw_degrees
        obj["game_hmapo"] = placement.hmapo
        obj["game_engine_anchor_y"] = placement.engine_y

    placements_collection["game_placements_total"] = stats["omap_cells"]
    placements_collection["game_placements_imported"] = (
        stats["placed"] if engine_culling else stats["omap_cells"] - stats["invalid_model_indices"]
    )
    placements_collection["game_placements_engine_culled"] = stats["culled_by_engine"] if engine_culling else 0
    placements_collection["game_landing_markers"] = stats["landing_markers"]
    placements_collection["game_invalid_model_indices"] = stats["invalid_model_indices"]
    return stats


def _map_index(values: Sequence[int], index: int) -> int:
    return int(values[index])


def _validate_texture_indices(map_data: MapData, texture_count: int) -> None:
    invalid: Dict[int, int] = {}
    total = map_data.size * map_data.size
    for values in (map_data.tmap1, map_data.tmap2):
        for i in range(total):
            value = normalize_texture_index(_map_index(values, i), map_data.profile)
            if value >= texture_count:
                invalid[value] = invalid.get(value, 0) + 1
    if invalid:
        summary = ", ".join("{} ({} cells)".format(k, v) for k, v in sorted(invalid.items())[:8])
        raise ValueError(
            "MAP references terrain texture indices not present in RSC: {}. "
            "RSC has {} textures.".format(summary, texture_count)
        )


def _make_mesh_chunk(
    map_data: MapData,
    material,
    atlas_info,
    x0: int,
    y0: int,
    chunk_cells: int,
    world_scale: float,
    vertical_scale: float,
    smooth_faces: bool,
):
    n = map_data.size
    terrain_cells = n - 1
    width = min(chunk_cells, terrain_cells - x0)
    height = min(chunk_cells, terrain_cells - y0)
    cell_pitch = BLENDER_UNITS_PER_CELL * world_scale
    max_y = terrain_cells * cell_pitch
    verts: List[Tuple[float, float, float]] = []

    for local_y in range(height + 1):
        gy = y0 + local_y
        row_offset = gy * n
        world_y = max_y - (gy * cell_pitch)
        for local_x in range(width + 1):
            gx = x0 + local_x
            world_x = gx * cell_pitch
            z = (
                map_data.hmap[row_offset + gx]
                * BLENDER_UNITS_PER_HEIGHT_STEP
                * vertical_scale
                * world_scale
            )
            verts.append((world_x, world_y, z))

    faces: List[Tuple[int, int, int]] = []
    face_uv_specs: List[Tuple[int, bool, int, int, Tuple[int, int, int]]] = []
    face_texture_ids: List[int] = []
    face_texture_layers: List[int] = []
    face_water_flags: List[int] = []
    face_fmap_values: List[int] = []
    face_lmap_values: List[int] = []
    face_omap_values: List[int] = []
    face_hmapo_values: List[int] = []
    face_fog_values: List[int] = []
    face_amb_values: List[int] = []

    row_stride = width + 1
    for local_y in range(height):
        gy = y0 + local_y
        global_row = gy * n
        for local_x in range(width):
            gx = x0 + local_x
            map_index = global_row + gx
            a = local_y * row_stride + local_x
            b = a + 1
            d = (local_y + 1) * row_stride + local_x
            c = d + 1

            flags = int(map_data.fmap[map_index])
            reverse = bool(flags & map_data.profile.reverse_flag)
            direction = flags & 0x03
            triangles = cell_triangle_corners(reverse)
            texture_ids = (
                normalize_texture_index(_map_index(map_data.tmap1, map_index), map_data.profile),
                normalize_texture_index(_map_index(map_data.tmap2, map_index), map_data.profile),
            )
            fog_index = (gy // 2) * (n // 2) + (gx // 2)
            corner_vertex_indices = (a, b, c, d)
            for layer_index, tri in enumerate(triangles):
                v_idx = tuple(corner_vertex_indices[corner] for corner in tri)
                faces.append((v_idx[0], v_idx[2], v_idx[1]))
                face_uv_specs.append((texture_ids[layer_index], reverse, direction, layer_index + 1, tri))
                face_texture_ids.append(texture_ids[layer_index])
                face_texture_layers.append(layer_index + 1)
                face_water_flags.append(1 if (flags & map_data.profile.water_flag) else 0)
                face_fmap_values.append(flags)
                face_lmap_values.append(int(map_data.lmap[map_index]))
                face_omap_values.append(int(map_data.omap[map_index]))
                face_hmapo_values.append(int(map_data.hmapo[map_index]))
                face_fog_values.append(int(map_data.fogsmap[fog_index]))
                face_amb_values.append(int(map_data.ambmap[fog_index]))

    mesh_name = "Terrain_{:04d}_{:04d}_Imporve5".format(x0, y0)
    mesh = bpy.data.meshes.new(mesh_name)
    mesh.from_pydata(verts, [], faces)
    mesh.update(calc_edges=True)
    if len(mesh.polygons) != len(face_uv_specs):
        raise RuntimeError("Blender mesh polygon count does not match generated face data.")

    uv_layer = mesh.uv_layers.new(name="CarnivoresUV")
    atlas_image, columns, rows, padding, tile_pitch = atlas_info
    atlas_width = columns * tile_pitch
    atlas_height = rows * tile_pitch

    for polygon_index, spec in enumerate(face_uv_specs):
        texture_index, reverse, direction, texture_layer, _tri = spec
        raw_tri_uvs = engine_triangle_uvs(reverse, texture_layer, direction)
        triangle_uvs = (raw_tri_uvs[0], raw_tri_uvs[2], raw_tri_uvs[1])
        polygon = mesh.polygons[polygon_index]
        if len(polygon.loop_indices) != 3:
            raise RuntimeError("Carnivores terrain face is not a triangle.")
        for loop_index, local_uv in zip(polygon.loop_indices, triangle_uvs):
            uv = _atlas_uv(
                texture_index,
                local_uv,
                atlas_width,
                atlas_height,
                columns,
                padding,
                tile_pitch,
            )
            uv_layer.data[loop_index].uv = uv
        polygon.use_smooth = smooth_faces

    mesh.materials.append(material)

    try:
        face_attributes = {
            "game_texture_index": ("INT", face_texture_ids),
            "game_texture_layer": ("INT", face_texture_layers),
            "game_water_flag": ("BOOLEAN", face_water_flags),
            "game_fmap_raw": ("INT", face_fmap_values),
            "game_lmap_raw": ("INT", face_lmap_values),
            "game_omap_raw": ("INT", face_omap_values),
            "game_hmapo_raw": ("INT", face_hmapo_values),
            "game_fogsmap_raw": ("INT", face_fog_values),
            "game_ambmap_raw": ("INT", face_amb_values),
        }
        for name, (data_type, values) in face_attributes.items():
            attribute = mesh.attributes.new(name, data_type, "FACE")
            for i, value in enumerate(values):
                attribute.data[i].value = bool(value) if data_type == "BOOLEAN" else int(value)
        if map_data.hmap2 is not None:
            hmap2_attr = mesh.attributes.new("game_hmap2_raw", "INT", "POINT")
            hmap_attr = mesh.attributes.new("game_hmap_raw", "INT", "POINT")
            row_stride_points = width + 1
            for local_y in range(height + 1):
                gy = y0 + local_y
                for local_x in range(width + 1):
                    gx = x0 + local_x
                    local_i = local_y * row_stride_points + local_x
                    source_i = gy * n + gx
                    hmap_attr.data[local_i].value = int(map_data.hmap[source_i])
                    hmap2_attr.data[local_i].value = int(map_data.hmap2[source_i])
    except Exception:
        pass

    obj = bpy.data.objects.new(mesh_name, mesh)
    obj["game_engine_profile"] = map_data.profile.key
    obj["map_cell_origin_x"] = x0
    obj["map_cell_origin_y"] = y0
    obj["map_chunk_width"] = width
    obj["map_chunk_height"] = height
    obj["importer_variant"] = "Imporve5"
    return obj


def _new_collection(parent, name):
    collection = bpy.data.collections.new(name)
    parent.children.link(collection)
    return collection


def import_map_into_blender(
    map_data: MapData,
    rsc_textures: RSCTextures,
    chunk_cells: int = 128,
    world_scale: float = 1.0,
    vertical_scale: float = 1.0,
    smooth_faces: bool = False,
    atlas_columns: int = 8,
    rsc_models: Sequence[RSCModel] = (),
    include_objects: bool = True,
    engine_culling: bool = True,
):
    if bpy is None:
        raise RuntimeError("This operation must be run from Blender.")
    if chunk_cells < 16 or chunk_cells > 512:
        raise ValueError("Chunk size must be between 16 and 512 cells.")
    if world_scale <= 0:
        raise ValueError("World scale must be greater than zero.")
    if vertical_scale <= 0:
        raise ValueError("Vertical scale must be greater than zero.")
    if rsc_textures.count < 2:
        raise ValueError("The RSC must contain at least two terrain textures.")

    _validate_texture_indices(map_data, rsc_textures.count)

    root = _new_collection(
        bpy.context.scene.collection,
        "Carnivores - {} [Imporve5]".format(os.path.basename(map_data.source_path)),
    )
    terrain_collection = _new_collection(root, "Terrain")
    atlas_collection = _new_collection(root, "Materials and Textures")

    atlas_image, columns, rows, padding, tile_pitch = _create_texture_atlas(rsc_textures, atlas_columns)
    atlas_image.name = "{}_TerrainAtlas_Imporve5".format(os.path.splitext(os.path.basename(map_data.source_path))[0])
    material = _create_terrain_material(atlas_image)

    image_empty = bpy.data.objects.new("Terrain Texture Atlas (packed) [Imporve5]", None)
    image_empty.empty_display_type = "IMAGE"
    image_empty.data = atlas_image
    image_empty.empty_display_size = 8.0
    image_empty.hide_viewport = True
    image_empty.hide_render = True
    atlas_collection.objects.link(image_empty)

    atlas_info = (atlas_image, columns, rows, padding, tile_pitch)
    n = map_data.size
    chunk_count = 0
    terrain_cells = n - 1
    for y0 in range(0, terrain_cells, chunk_cells):
        for x0 in range(0, terrain_cells, chunk_cells):
            obj = _make_mesh_chunk(
                map_data,
                material,
                atlas_info,
                x0,
                y0,
                chunk_cells,
                world_scale,
                vertical_scale,
                smooth_faces,
            )
            terrain_collection.objects.link(obj)
            chunk_count += 1

    object_stats = {
        "omap_cells": 0,
        "placed": 0,
        "culled_by_engine": 0,
        "landing_markers": 0,
        "invalid_model_indices": 0,
    }
    if include_objects and rsc_models:
        object_stats = _build_object_placements(
            root, map_data, rsc_models, world_scale, vertical_scale, engine_culling
        )

    root["importer_variant"] = "Imporve5"
    root["game_engine_profile"] = map_data.profile.key
    root["game_map_size"] = n
    root["game_default_blender_units_per_cell"] = BLENDER_UNITS_PER_CELL * world_scale
    root["game_default_blender_units_per_height_step"] = (
        BLENDER_UNITS_PER_HEIGHT_STEP * world_scale * vertical_scale
    )
    root["game_world_scale_multiplier"] = world_scale
    root["game_chunk_cells"] = chunk_cells
    root["game_terrain_textures"] = rsc_textures.count
    root["game_terrain_cells_per_axis"] = terrain_cells
    root["game_terrain_faces"] = terrain_cells * terrain_cells * 2
    root["game_source_map"] = os.path.abspath(map_data.source_path)
    root["game_source_rsc"] = os.path.abspath(rsc_textures.source_path)
    root["game_rsc_model_count"] = len(rsc_models)
    root["game_objects_imported"] = bool(include_objects and rsc_models)
    root["game_engine_yhi_culling_applied"] = bool(include_objects and engine_culling)
    root["game_object_placements_total"] = object_stats["omap_cells"]
    root["game_object_placements_visible"] = object_stats["placed"]
    root["game_object_placements_engine_culled"] = object_stats["culled_by_engine"]
    root["game_object_invalid_model_indices"] = object_stats["invalid_model_indices"]

    used_map_indices = (y * n + x for y in range(terrain_cells) for x in range(terrain_cells))
    root["game_object_cells"] = sum(1 for i in used_map_indices if map_data.omap[i] not in (255, 254))
    used_map_indices = (y * n + x for y in range(terrain_cells) for x in range(terrain_cells))
    root["game_landing_markers"] = sum(1 for i in used_map_indices if map_data.omap[i] == 254)
    used_map_indices = (y * n + x for y in range(terrain_cells) for x in range(terrain_cells))
    root["game_water_cells"] = sum(
        1 for i in used_map_indices if (int(map_data.fmap[i]) & map_data.profile.water_flag)
    )
    root["game_map_plane_storage"] = (
        "HMap/TMap1/TMap2/OMap/FMap/LMap/HMap2/HMapO/FogsMap/AmbMap parsed; "
        "Imporve5 Y-orientation and UV mapping applied."
    )

    return root, chunk_count


if bpy is not None:  # pragma: no branch
    class IMPORT_SCENE_OT_carnivores_map_imporve5(bpy.types.Operator, ImportHelper):
        """Imporve5: Import Carnivores MAP + matching RSC terrain."""
        bl_idname = "import_scene.carnivores_map_imporve5"
        bl_label = "Import Carnivores Map [Imporve5]"
        bl_options = {"REGISTER", "UNDO"}

        filename_ext = ".map"
        filter_glob: StringProperty(default="*.map", options={"HIDDEN"})
        rsc_filepath: StringProperty(
            name="RSC file",
            description="Matching resource file containing terrain textures and object models",
            subtype="FILE_PATH",
        )
        prj_filepath: StringProperty(
            name="PRJ file",
            description="Optional project file used to name the RSC object models",
            subtype="FILE_PATH",
        )
        include_objects: BoolProperty(
            name="Import placed objects",
            description="Build RSC object meshes and place them according to OMap/FMap/HMap",
            default=True,
        )
        engine_culling: BoolProperty(
            name="Apply engine YHi culling",
            description="Omit objects rejected by the source renderer's YHi versus HMap test",
            default=True,
        )
        engine_version: EnumProperty(
            name="Game version",
            items=(
                ("AUTO", "Auto detect", "Detect the MAP layout by its byte size"),
                ("CARNIVORES_1998", "Carnivores (1998)", "512 x 512 MAP layout"),
                ("CARNIVORES_2", "Carnivores 2", "1024 x 1024 MAP layout"),
                ("ICE_AGE", "Carnivores: Ice Age", "1024 x 1024 MAP layout"),
            ),
            default="AUTO",
        )
        day_night: EnumProperty(
            name="Lightmap",
            items=(
                ("0", "Dawn", "Use the dawn lightmap"),
                ("1", "Day", "Use the day lightmap"),
                ("2", "Night", "Use the night lightmap"),
            ),
            default="1",
        )
        chunk_cells: IntProperty(
            name="Chunk size",
            description="Cells per terrain mesh chunk; smaller chunks reduce Blender memory spikes",
            default=128,
            min=16,
            max=512,
        )
        vertical_scale: FloatProperty(
            name="Vertical scale",
            description="Additional multiplier applied to height only",
            default=1.0,
            min=0.01,
            max=100.0,
        )
        world_scale: FloatProperty(
            name="World scale",
            description=(
                "Multiplier for the default display convention (1 cell = 4 Blender units); "
                "the game files themselves store engine units, not metres"
            ),
            default=1.0,
            min=0.0001,
            max=1000.0,
        )
        atlas_columns: IntProperty(
            name="Atlas columns",
            description="Number of terrain texture tiles across the packed atlas",
            default=8,
            min=1,
            max=32,
        )
        smooth_faces: BoolProperty(
            name="Smooth normals",
            description="Smooth shading across terrain triangles; geometry and UVs remain unchanged",
            default=False,
        )

        def invoke(self, context, event):
            if self.filepath:
                candidate = find_sibling_rsc(self.filepath)
                if os.path.isfile(candidate):
                    self.rsc_filepath = candidate
                prj_candidate = find_sibling_prj(self.filepath)
                if os.path.isfile(prj_candidate):
                    self.prj_filepath = prj_candidate
            return ImportHelper.invoke(self, context, event)

        def draw(self, context):
            layout = self.layout
            layout.label(text="Variant: Imporve5", icon="CHECKMARK")
            layout.prop(self, "rsc_filepath")
            layout.prop(self, "prj_filepath")
            layout.prop(self, "engine_version")
            layout.prop(self, "day_night")
            layout.separator()
            layout.prop(self, "chunk_cells")
            layout.prop(self, "world_scale")
            layout.prop(self, "vertical_scale")
            layout.prop(self, "atlas_columns")
            layout.prop(self, "smooth_faces")
            layout.separator()
            layout.prop(self, "include_objects")
            if self.include_objects:
                layout.prop(self, "engine_culling")

        def execute(self, context):
            map_path = bpy.path.abspath(self.filepath)
            rsc_path = bpy.path.abspath(self.rsc_filepath) if self.rsc_filepath else ""
            if not rsc_path:
                rsc_path = find_sibling_rsc(map_path)
            if not os.path.isfile(rsc_path):
                self.report({"ERROR"}, "Matching RSC file was not found: {}".format(rsc_path))
                return {"CANCELLED"}

            try:
                map_data = parse_map_file(
                    map_path,
                    self.engine_version,
                    int(self.day_night),
                )
                prj_path = bpy.path.abspath(self.prj_filepath) if self.prj_filepath else ""
                if not prj_path:
                    prj_path = find_sibling_prj(map_path)
                archive = parse_rsc_archive_file(rsc_path, map_data.profile, prj_path)
                rsc = archive.textures
                root, chunk_count = import_map_into_blender(
                    map_data,
                    rsc,
                    self.chunk_cells,
                    self.world_scale,
                    self.vertical_scale,
                    self.smooth_faces,
                    self.atlas_columns,
                    archive.models,
                    self.include_objects,
                    self.engine_culling,
                )
                for warning in map_data.warnings + archive.warnings:
                    self.report({"WARNING"}, warning)
                message = (
                    "[Imporve5] Imported {}: {} x {} map samples, {} terrain textures, {} chunks, "
                    "{} RSC models and {} object placements ({} culled by engine rule)."
                    .format(
                        map_data.profile.label,
                        map_data.size,
                        map_data.size,
                        rsc.count,
                        chunk_count,
                        len(archive.models),
                        root.get("game_object_placements_visible", 0),
                        root.get("game_object_placements_engine_culled", 0),
                    )
                )
                self.report({"INFO"}, message)
                return {"FINISHED"}
            except Exception as exc:
                self.report({"ERROR"}, "[Imporve5] Carnivores import failed: {}".format(exc))
                return {"CANCELLED"}


    def menu_func_import(self, context):
        self.layout.operator(
            IMPORT_SCENE_OT_carnivores_map_imporve5.bl_idname,
            text="Carnivores Map (.map) [Imporve5]",
        )


    _CLASSES = (IMPORT_SCENE_OT_carnivores_map_imporve5,)

    def register():
        for cls in _CLASSES:
            bpy.utils.register_class(cls)
        bpy.types.TOPBAR_MT_file_import.append(menu_func_import)


    def unregister():
        bpy.types.TOPBAR_MT_file_import.remove(menu_func_import)
        for cls in reversed(_CLASSES):
            bpy.utils.unregister_class(cls)

else:
    def register():
        raise RuntimeError("Register this add-on from inside Blender.")

    def unregister():
        return None


if __name__ == "__main__" and bpy is not None:
    register()