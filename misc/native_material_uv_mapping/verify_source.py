"""Source/reference contract checks; deliberately does not compile or execute Godot."""
from pathlib import Path
import math
import re
import struct
import subprocess
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
def read(name):
    return (ROOT / name).read_text(encoding="utf-8")
def require(ok, label):
    assert ok, label
    print("PASS", label)
h = read("scene/resources/material.h")
c = read("scene/resources/material.cpp")
g = read("modules/gltf/gltf_document.cpp")
rt = read("servers/rendering/renderer_rd/forward_clustered/render_raytracing.cpp")
rh = read("servers/rendering/renderer_rd/forward_clustered/render_raytracing.h")
shader = "servers/rendering/renderer_rd/shaders/raytracing/"
data = read(shader + "raytracing_data_inc.glsl")
eval_src = read(shader + "raytracing_material_eval_inc.glsl")
hit = read(shader + "scene_raytracing_raygen.glsl")
samplers = read(shader + "raytracing_samplers_inc.glsl")
names = re.findall(r'PropertyInfo\(Variant::INT, "mapping_(\w+)_channel"', c)
assert len(set(names)) == len(names) == 19
xml = ET.fromstring(read("doc/classes/BaseMaterial3D.xml"))
members = {e.attrib["name"] for e in xml.findall("./members/member")}
for slot in names:
    for field in ("channel", "scale", "offset", "rotation", "filter", "repeat"):
        prop = f"mapping_{slot}_{field}"
        assert f'"{prop}"' in c and prop in members
require(True, "19 slots x 6 indexed inspector/serialization properties and API documentation")
for api in ("uv_channel", "uv_scale", "uv_offset", "uv_rotation", "sampler_filter", "sampler_repeat"):
    for op in ("get", "set"):
        method = f"{op}_texture_{api}"
        assert method in h and f'BaseMaterial3D::{method}' in c
        assert xml.find(f"./methods/method[@name='{method}']") is not None
require(True, "native getter/setter declarations, definitions and documentation")
for flag in ("INDEPENDENT_UV", "INDEPENDENT_UV2"):
    name = "RT_MAT_FLAG_" + flag
    cpu = re.search(rf"{name} = (\d+)u", rh).group(1)
    gpu = re.search(rf"#define {name} (\d+)u", data).group(1)
    assert cpu == gpu
assert struct.calcsize("<6f2I") == 32
assert "sizeof(mappings) == 192" in rt and "RT_MAPPING_PREFIX_SIZE = 192u" in data
assert "sizeof(RT_MaterialData) == 128" in rh
assert "words.v[7]" in data and "rt_custom_uniform_address(rt_mat)" in hit
require(True, "RTX material flags, prefix layout and custom UBO offset")
for mode, expected in enumerate(("NEAREST_CLAMP", "LINEAR_CLAMP", "NEAREST_WITH_MIPMAPS_CLAMP", "LINEAR_WITH_MIPMAPS_CLAMP", "NEAREST_WITH_MIPMAPS_ANISOTROPIC_CLAMP", "LINEAR_WITH_MIPMAPS_ANISOTROPIC_CLAMP", "NEAREST_REPEAT", "LINEAR_REPEAT", "NEAREST_WITH_MIPMAPS_REPEAT", "LINEAR_WITH_MIPMAPS_REPEAT", "NEAREST_WITH_MIPMAPS_ANISOTROPIC_REPEAT", "LINEAR_WITH_MIPMAPS_ANISOTROPIC_REPEAT"), 1):
    assert re.search(rf"case {mode}u:.*SAMPLER_{expected}\)", samplers)
assert "sample_material_texture(uint p_texture, vec2 uv, uint mat_flags)" in eval_src
assert "mapping.sampler_mode" in read(shader+"raytracing_shadow_query_inc.glsl")
require(True, "12 RTX sampler IDs, procedural overload and alpha/shadow sampling")
fog = read("servers/rendering/renderer_rd/shaders/environment/volumetric_fog_ray_query_inc.glsl")
fog_host = read("servers/rendering/renderer_rd/forward_clustered/render_raytracing_fog_shadows.cpp")
assert "#define RT_MATERIAL_SAMPLER_SET 1" in fog
assert "#define RT_MATERIAL_SAMPLER_SET 0" in samplers
assert "|| defined(USE_RAY_QUERY_SHADOWS)" in samplers
assert fog.index("uniform texture2D bindless_textures[]") < fog.index("raytracing_samplers_inc.glsl") < fog.index("raytracing_shadow_query_inc.glsl")
assert [int(n) for n in re.findall(r"layout\(set = RT_MATERIAL_SAMPLER_SET, binding = (\d+)\)", samplers)] == list(range(16, 28))
assert "samplers_rd_get_default().append_uniforms(uniforms, 16)" in fog_host
assert "binding = 3) uniform sampler" not in fog
require(True, "fog ray-query sampler visibility and matching descriptor bindings")
for path in ("drivers/gles3/shaders/scene.glsl", "servers/rendering/renderer_rd/shaders/forward_clustered/scene_forward_clustered.glsl", "servers/rendering/renderer_rd/shaders/forward_mobile/scene_forward_mobile.glsl"):
    assert "mat3 material_uv_frame(vec3 p, mat3 fallback, vec3 uv_channel, vec4 basis)" in read(path)
assert "rt_mapping_triangle_frame" in read(shader+"raytracing_hit_inc.glsl")
assert "TYPE_VEC3, TYPE_MAT3, TYPE_VEC3, TYPE_VEC4, TYPE_VOID" in read("servers/rendering/shader_language.cpp")
require(True, "raster/RT tangent-frame entry points and four-argument shader builtin")
assert "height_basis" in c and "raw_delta" in c and "mapping_rt_flags" in c
assert "material_uv_for_slot" in eval_src
assert "roughness_uv.sampler_mode == metallic_uv.sampler_mode" in eval_src
assert "if (is_base_material && (mapping_flags & 1))" in rt
require(True, "height displacement, shared ORM fetch condition and legacy RT fast path")
assert "transform.get" in g and "_gltf_same_mr_mapping" in g
assert "rough == metal" in g and "ao_slot" in g
assert "get_wrap_mode() == p_repeats" in g
assert '"mapping_metallic_" + mapping_component' in g
require(True, "glTF packed MR, separate AO, sampler identity and animation paths")
for path in ("scene/resources/mesh.cpp", "scene/resources/3d/importer_mesh.cpp", "editor/import/3d/resource_importer_scene.cpp", "scene/3d/lightmap_gi.cpp"):
    assert "uses_material_uv2()" in read(path)
require(True, "UV ownership guards in both unwrap APIs, automatic import and lightmap baking")
# Independent mathematical reference for planar mapping; not a shader execution.
def frame(a,b):
    d=a[0]*b[1]-a[1]*b[0]
    if abs(d)<1e-12:
        return None
    t=(b[1]/d, -a[1]/d)
    n=math.hypot(*t)
    t=(t[0]/n,t[1]/n)
    v=(-b[0]/d,a[0]/d)
    sign=1 if (-t[1]*v[0]+t[0]*v[1])>=0 else -1
    return t,sign
assert frame((1,0),(0,1)) == ((1,0),1)
assert frame((-1,0),(0,1)) == ((-1,0),-1)
assert frame((0,2),(-3,0)) == ((0,-1),1)
assert frame((1,0),(2,0)) is None
require(True, "reference tangent math: identity, mirror, rotated nonuniform scale, degeneracy")
subprocess.run(["git","-c","core.safecrlf=false","diff","--check","6d3c60945be6b202fbf97fa7c90bb2bb560daf97"],cwd=ROOT,check=True)
require(True, "full diff whitespace checks")
print("11 source/reference groups passed; no compiler, renderer, native test or runtime result implied.")
