# Materials with Python

Run with `ue_python`, or the engine's Python toolset. `unreal.MaterialEditingLibrary` is native: for it you
need only PythonScriptPlugin. `EditorAssetLibrary` needs the plugin EditorScriptingUtilities, which is off
by default. All of it ran on 5.9.0 [tested]. When unsure:
```python
import unreal
[n for n in dir(unreal.MaterialEditingLibrary) if not n.startswith("_")]
```

## The calls that matter

| Call | Note |
|---|---|
| `create_material_expression(mat, Class, x, y)` | also `..._in_function(fn, Class, x, y)` |
| `create_material_function_call(mat_or_fn, fn, x, y)` | makes the node **with its pins**. Setting `material_function` on a bare node doesn't |
| `connect_material_expressions(a, "out", b, "in")` | `""` = first pin. `False` on a wrong name: assert it |
| `connect_material_property(a, "out", unreal.MaterialProperty.MP_X)` | the same |
| `get_material_expression_input_names(node)`, `..._output_names(node)` | read pin names, don't guess them |
| `recompile_material(mat)` | blocks, **returns the errors as strings**. Needs a renderer: with `-nullrhi` it raises |
| `get_material_error_expressions(mat)` | the nodes behind those errors |
| `get_statistics(mat)` | of the last compile |
| `set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_X, True)` | then save. `set_material_usage` is deprecated |
| `update_material_function(fn, None)` | pushes an edited function to its users |
| `update_material_instance(mi)` | after parameter changes |

Reading a graph works in 5.9: `get_material_expressions(mat)`, `get_inputs_for_material_expression(mat, node)`,
`get_material_property_input_node(mat, prop)`, `get_material_used_textures(mat_or_instance)` (replaces
`get_used_textures`). Repairing works too: `disconnect_material_expressions`, `disconnect_material_property`,
`delete_material_expression`, `delete_unused_expressions`, `duplicate_material_expression`. There are calls for
comment boxes and named reroutes.

Pins that surprise: texture samples give `RGB`, `R`, `G`, `B`, `A`, `RGBA`. A static switch has `True` and `False`.
Desaturation has `Input` and `Fraction`.

## A master material

```python
import unreal
at, mel = unreal.AssetToolsHelpers.get_asset_tools(), unreal.MaterialEditingLibrary
MP, U, M = unreal.MaterialProperty, unreal.MaterialUsage, unreal
PATH, NAME = "/Game/Materials", "M_Master_Surface"
assert not unreal.EditorAssetLibrary.does_asset_exist(f"{PATH}/{NAME}")   # create_asset gives None if it exists

mat = at.create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())

def node(cls, x, y, **props):
    n = mel.create_material_expression(mat, cls, x, y)
    for k, v in props.items(): n.set_editor_property(k, v)
    return n
def wire(a, out, b, inp): assert mel.connect_material_expressions(a, out, b, inp), (out, inp)
def pin(a, out, prop):    assert mel.connect_material_property(a, out, prop), prop
def tex(name, path, y):   # setting "texture" also picks the right sampler type
    return node(M.MaterialExpressionTextureSampleParameter2D, -800, y,
                parameter_name=name, texture=unreal.load_asset(path))

base = tex("BaseColorTex", "/Game/Textures/T_Rock_BC", -300)
tint = node(M.MaterialExpressionVectorParameter, -800, -50, parameter_name="Tint",
            default_value=unreal.LinearColor(1, 1, 1, 1))
mul = node(M.MaterialExpressionMultiply, -400, -200)
wire(base, "RGB", mul, "A"); wire(tint, "", mul, "B"); pin(mul, "", MP.MP_BASE_COLOR)

pin(tex("NormalTex", "/Game/Textures/T_Rock_N", 150), "RGB", MP.MP_NORMAL)

orm = tex("ORMTex", "/Game/Textures/T_Rock_ORM", 450)
scale = node(M.MaterialExpressionScalarParameter, -600, 700, parameter_name="RoughnessScale", default_value=1.0)
rough = node(M.MaterialExpressionMultiply, -350, 550)
wire(orm, "G", rough, "A"); wire(scale, "", rough, "B")
pin(orm, "R", MP.MP_AMBIENT_OCCLUSION); pin(rough, "", MP.MP_ROUGHNESS); pin(orm, "B", MP.MP_METALLIC)

mel.set_base_material_usage(mat, U.MATUSAGE_NANITE, True)
errors = list(mel.recompile_material(mat))
unreal.EditorAssetLibrary.save_loaded_asset(mat)
errors        # last line: the answer. Empty = it compiled
```
Set compression and sRGB **before** this: the sampler type is picked when the texture goes into the node. If you
change them later, set `texture` again, or the compile fails with "Sampler type is X, should be Y".

Other settings: `mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)`, `"shading_model"`
(`unreal.MaterialShadingModel.MSM_UNLIT`), `"two_sided"`, `"material_domain"`
(`unreal.MaterialDomain.MD_DEFERRED_DECAL`, which also needs `BLEND_TRANSLUCENT`), then recompile.

Keep the script in git and make the material again from it. To change somebody else's graph, read it first with
`get_material_expressions`.

## Instances

```python
mi = at.create_asset("MI_Rock", "/Game/Materials/Instances", unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mel.set_material_instance_parent(mi, parent)     # the factory's own parent can't be set from Python
mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(0.6, 0.55, 0.5, 1))
mel.set_material_instance_scalar_parameter_value(mi, "RoughnessScale", 0.9)
mel.set_material_instance_texture_parameter_value(mi, "BaseColorTex", unreal.load_asset("/Game/Textures/T_Rock_BC"))
mel.update_material_instance(mi)
unreal.EditorAssetLibrary.save_loaded_asset(mi)
(list(mel.get_scalar_parameter_names(parent)), mel.get_material_instance_scalar_parameter_value(mi, "RoughnessScale"))
```
Read a value back to see that it took. Switches: `set_material_instance_static_switch_parameter_value`, where each new
combination compiles.

Assign: `mesh_asset.set_material(0, mi)` changes every use of the mesh. `component.set_material(0, mi)` changes one
actor and is saved with the level.

## Functions

Create with `unreal.MaterialFunctionFactoryNew()` and class `unreal.MaterialFunction`. Inputs are
`MaterialExpressionFunctionInput` (`input_name`, `input_type` = `unreal.FunctionInputType.FUNCTION_INPUT_SCALAR`),
outputs `MaterialExpressionFunctionOutput` (`output_name`). Wire as above, then `update_material_function(fn, None)`
and save. Use it with `create_material_function_call`.

## Textures

```python
TCS = unreal.TextureCompressionSettings
KINDS = {"_N": (TCS.TC_NORMALMAP, False), "_ORM": (TCS.TC_MASKS, False), "_M": (TCS.TC_ALPHA, False)}

task = unreal.AssetImportTask()
for k, v in dict(filename=SRC, destination_path="/Game/Textures", automated=True,
                 replace_existing=True, save=True).items():
    task.set_editor_property(k, v)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

wrong = []
for p in unreal.EditorAssetLibrary.list_assets("/Game/Textures", recursive=True):
    t = unreal.load_asset(p)
    if not isinstance(t, unreal.Texture2D): continue
    for suffix, (comp, srgb) in KINDS.items():
        if t.get_name().endswith(suffix) and (t.get_editor_property("compression_settings") != comp
                                              or t.get_editor_property("srgb") != srgb):
            t.set_editor_property("compression_settings", comp)
            t.set_editor_property("srgb", srgb)
            unreal.EditorAssetLibrary.save_loaded_asset(t)
            wrong.append(p)
wrong
```

## Traps

- `recompile_material` forgotten: the asset keeps the old shader.
- A master material with hundreds of instances compiles for a long time. Do all edits, then compile once.
- Expression positions are only for people. `layout_material_expressions(mat)` tidies up at the end.
- `unreal.ScopedEditorTransaction("...")` round the edits gives the person an undo.
