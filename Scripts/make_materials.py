"""Imports the textures of make_textures.py and makes the plugin's materials. Run it in the editor's Python:

    import sys; sys.argv = ['', '<folder with the textures>']; exec(open('<this file>').read())

To make them again, first delete Content/Materials and Content/Graffiti with the editor closed.
"""
import os
import sys

import unreal

SOURCE = sys.argv[1]
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
FLOAT1 = unreal.CustomMaterialOutputType.CMOT_FLOAT1
FLOAT3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3


def texture(name, folder):
    task = unreal.AssetImportTask()
    task.filename = os.path.join(SOURCE, name + '.png')
    task.destination_path = folder
    task.automated = task.replace_existing = True
    task.save = False
    TOOLS.import_asset_tasks([task])
    asset = unreal.load_asset(folder + '/' + name)
    if name.endswith('_N'):
        asset.set_editor_property('srgb', False)
        asset.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif name.endswith('_M'):
        asset.set_editor_property('srgb', False)
        asset.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS)
    elif 'Graffiti' in name:
        asset.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
        asset.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    EAL.save_loaded_asset(asset)
    return asset


def new(path, cls, factory):
    # The plugin's classes hold on to their materials from the start, and Unreal can't empty those
    assert not EAL.does_asset_exist(path), 'Delete Content/Materials and Content/Graffiti first, with the editor closed'
    folder, name = path.rsplit('/', 1)
    return TOOLS.create_asset(name, folder, cls, factory())


def node(m, cls, y, x=-900, **properties):
    e = MEL.create_material_expression(m, cls, x, y)
    for key, value in properties.items():
        e.set_editor_property(key, value)
    return e


def custom(m, code, inputs, output, y, x=-350):
    e = node(m, unreal.MaterialExpressionCustom, y, x, code=code, output_type=output)
    listed = []
    for name in inputs:
        i = unreal.CustomInput()
        i.set_editor_property('input_name', name)
        listed.append(i)
    e.set_editor_property('inputs', listed)
    for name, (source, pin) in inputs.items():
        assert MEL.connect_material_expressions(source, pin, e, name), name
    return e


def surface(textures):
    m = new('/SkateparkGen/Materials/M_Skatepark', unreal.Material, unreal.MaterialFactoryNew)
    uv = node(m, unreal.MaterialExpressionTextureCoordinate, -600, -1700)
    vertex = node(m, unreal.MaterialExpressionVertexColor, 900)
    scalar = lambda name, value, y: node(m, unreal.MaterialExpressionScalarParameter, y, -1700, parameter_name=name, default_value=value)
    tile, joint = scalar('TileMetres', 3.0, -480), scalar('JointMetres', 3.0, -360)
    is_metal = scalar('Metal', 0.0, -240)
    marks = scalar('WheelMarks', 1.0, -120)
    paint = node(m, unreal.MaterialExpressionVectorParameter, 1100, parameter_name='PaintColor', default_value=unreal.LinearColor(0.1, 0.2, 0.3, 1))
    bright = node(m, unreal.MaterialExpressionVectorParameter, 1300, parameter_name='Tint', default_value=unreal.LinearColor(1, 1, 1, 1))
    small = custom(m, 'return uv / t;', {'uv': (uv, ''), 't': (tile, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2, -600, -1350)
    # The same texture much larger, so that the tiles can't be seen from afar
    large = custom(m, 'return uv.yx / (t * 4.37) + 0.31;', {'uv': (uv, ''), 't': (tile, '')}, unreal.CustomMaterialOutputType.CMOT_FLOAT2, -450, -1350)
    kinds = {'D': unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, 'N': unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, 'M': unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}

    def sample(name, kind, at, y):
        e = node(m, unreal.MaterialExpressionTextureSampleParameter2D, y, parameter_name=name, texture=textures['T_Concrete_' + kind], sampler_type=kinds[kind])
        MEL.connect_material_expressions(at, '', e, 'UVs')
        return e

    color = sample('Color', 'D', small, -700)
    normal = sample('Normal', 'N', small, -450)
    mask = sample('Mask', 'M', small, -200)
    far = sample('Mask', 'M', large, 50)
    inputs = {'c': (color, 'RGB'), 'k': (mask, 'RGB'), 'f': (far, 'RGB'), 'uv': (uv, ''), 'j': (joint, ''), 'w': (vertex, 'R'), 'g': (vertex, 'G'),
              'v': (vertex, 'B'), 'a': (vertex, 'A'), 'paint': (paint, ''), 'tint': (bright, ''), 'met': (is_metal, ''), 'wm': (marks, '')}
    shared = '''
float2 d = abs(frac(uv / max(j, 0.01) + 0.5) - 0.5) * j;
float px = max(fwidth(uv.x) + fwidth(uv.y), 0.0001);
float gap = j > 0.01 ? (1 - smoothstep(0.006, 0.009 + px, min(d.x, d.y))) * saturate(0.03 / px) : 0;
float dirt = saturate(g * 1.25 - k.g * 0.5) * (1 - met);
float chip = smoothstep(0.585, 0.63, k.b * 0.5 + f.g * 0.38 + k.g * 0.12 + w * 0.2);
float painted = a * (1 - chip);
float rust = met * saturate((k.g - 0.35) * 1.6) * saturate(1.15 - w);
float grey = wm * saturate(w * 1.2 + (f.g - 0.45) * 1.1) * saturate(k.b * 1.3);
'''
    base = custom(m, shared + '''
float3 o = c * tint.rgb * lerp(0.86, 1.14, v) * lerp(0.80, 1.18, f.g);
o = lerp(o, paint.rgb * lerp(0.75, 1.2, k.g), painted * 0.92);
o = lerp(o, o * 0.62, grey * (1 - met));
o = lerp(o, float3(0.17, 0.075, 0.035) * lerp(0.6, 1.4, k.b), rust);
o = lerp(o, o * float3(0.46, 0.42, 0.36), dirt);
return lerp(o, float3(0.035, 0.033, 0.03), gap * 0.85);''', inputs, FLOAT3, -300)
    rough = custom(m, shared + '''
float r = k.r;
r = lerp(r, 0.52 + 0.15 * k.b, painted);
r = lerp(r, r * 0.78, grey);
r = lerp(r, r * 0.6, met * w);
r = lerp(r, 0.85, rust);
return saturate(lerp(r, 0.92, max(gap, dirt * 0.8)));''', inputs, FLOAT1, 150)
    metal = custom(m, shared + 'return met * (1 - rust);', inputs, FLOAT1, 500)
    MEL.connect_material_property(base, '', MP.MP_BASE_COLOR)
    MEL.connect_material_property(rough, '', MP.MP_ROUGHNESS)
    MEL.connect_material_property(metal, '', MP.MP_METALLIC)
    MEL.connect_material_property(normal, 'RGB', MP.MP_NORMAL)
    m.set_editor_property('two_sided', False)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    for name, kind, values, tint in (
            ('Floor', 'Concrete', {'TileMetres': 3.3, 'JointMetres': 3.0, 'WheelMarks': 0.7}, (0.60, 0.60, 0.61)),
            ('Concrete', 'Concrete', {'TileMetres': 2.6, 'JointMetres': 0.0, 'WheelMarks': 0.9}, (0.80, 0.785, 0.76)),
            ('Wood', 'Wood', {'TileMetres': 1.2, 'JointMetres': 0.0, 'WheelMarks': 0.5}, (1, 1, 1)),
            ('Metal', 'Metal', {'TileMetres': 0.8, 'JointMetres': 0.0, 'WheelMarks': 0.0, 'Metal': 1.0}, (1, 1, 1))):
        i = new('/SkateparkGen/Materials/MI_Skatepark_' + name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew)
        MEL.set_material_instance_parent(i, m)
        for parameter, texture_kind in (('Color', 'D'), ('Normal', 'N'), ('Mask', 'M')):
            MEL.set_material_instance_texture_parameter_value(i, parameter, textures['T_%s_%s' % (kind, texture_kind)])
        for parameter, value in values.items():
            MEL.set_material_instance_scalar_parameter_value(i, parameter, value)
        MEL.set_material_instance_vector_parameter_value(i, 'Tint', unreal.LinearColor(*tint, 1))
        MEL.update_material_instance(i)
        EAL.save_loaded_asset(i)


def graffiti(textures):
    m = new('/SkateparkGen/Graffiti/M_Graffiti', unreal.Material, unreal.MaterialFactoryNew)
    m.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    picture = node(m, unreal.MaterialExpressionTextureSampleParameter2D, 0, parameter_name='Picture', texture=textures[0])
    faded = custom(m, 'return c * 0.82 + 0.015;', {'c': (picture, 'RGB')}, FLOAT3, 0)
    opacity = custom(m, 'return a * 0.93;', {'a': (picture, 'A')}, FLOAT1, 200)
    rough = node(m, unreal.MaterialExpressionConstant, 400, -350, r=0.62)
    MEL.connect_material_property(faded, '', MP.MP_BASE_COLOR)
    MEL.connect_material_property(opacity, '', MP.MP_OPACITY)
    MEL.connect_material_property(rough, '', MP.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    for index, each in enumerate(textures):
        i = new('/SkateparkGen/Graffiti/MI_Graffiti_%d' % (index + 1), unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew)
        MEL.set_material_instance_parent(i, m)
        MEL.set_material_instance_texture_parameter_value(i, 'Picture', each)
        MEL.update_material_instance(i)
        EAL.save_loaded_asset(i)


surface({name: texture(name, '/SkateparkGen/Textures') for name in ['T_%s_%s' % (s, k) for s in ('Concrete', 'Wood', 'Metal') for k in 'DNM']})
graffiti([texture('T_Graffiti_%d' % i, '/SkateparkGen/Textures') for i in range(1, 9)])
