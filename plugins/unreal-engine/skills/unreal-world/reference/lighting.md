# Light: an interior and a street at night

Daylight and the sky are in `outdoor-and-large-maps.md`.

Tags as in `SKILL.md`. File names are from the 5.9 engine source.

## Exposure first

Set it once per area, then never use it to repair a lamp.

**Use manual exposure** for a dark place. Automatic exposure is the default (histogram, EV100 from −10 to 20, up 3, down 1). [source, `Scene.h`] With that range it turns night into grey day and pumps at each lamp.

**The trap.** In manual mode the setting *Apply Physical Camera Exposure* is **on** by default. The camera default of f/4, 1/60 s and ISO 100 gives EV100 of 9.9, right for a bright office. A night scene is black. Turn it off and the bias alone decides: `EV100 = -bias`. [source, `PostProcessEyeAdaptation.cpp`]

```python
import unreal
def manual_exposure(volume, ev100):
    s = volume.get_editor_property("settings")
    for k, v in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                 ("auto_exposure_apply_physical_camera_exposure", False),
                 ("auto_exposure_bias", -float(ev100))):
        s.set_editor_property("override_" + k, True)
        s.set_editor_property(k, v)
    volume.set_editor_property("settings", s)     # a struct: write it back
    volume.set_editor_property("unbound", True)
```

**What EV to pick.** At EV100 of N, a surface of 2^N cd/m² comes out at 1.0 before the film curve, with the engine's default lens setting. [source] Middle grey is about 0.18. So for a surface you want in middle grey: `EV100 = log2(luminance / 0.18)`, and `luminance = lux × albedo / 3.14`.

| Lamp and distance | Light on the surface | EV100 that shows it as middle grey [calculated] |
|---|---|---|
| Candle (12 lm), 1 m, pale wall | 1 lux | −1 |
| 800 lm bulb, 2 m, pale wall | 16 lux | 3 |
| 36 W tube (3350 lm), 2 m, pale wall | 67 lux | 5 |
| 70 W sodium lamp (6300 lm), 6 m, wet asphalt | 56 lux | 3 |

Photographers' tables agree only roughly: night street scenes are listed from EV 2 to 8, depending on the table. [practice]

**Our choice** [judgement]: EV100 of 3 for a night street and the dim rooms that open onto it. Make rooms darker with fewer, weaker or broken lamps, not with another exposure. One value keeps the street right when seen through a window.

If one picture must hold a lamp and a black corner, use local exposure (highlight and shadow contrast scale, default 1.0 each [source]) at about 0.8. Lower looks like a phone filter. [judgement]

## Real lamps

Set `intensity_units` before `intensity`. Units are Unitless, Candelas, Lumens, EV and Nits. [source, `Scene.h`]

| Lamp | Lumens | Kelvin | Source |
|---|---|---|---|
| Candle | 12 | 1900 | common knowledge |
| 60 W bulb, or LED equal to it | 800 | 2700 | common knowledge |
| T8 tube, 36 W, 120 cm | 3350 | 4000 (others 3000 to 6500) | maker's data sheet |
| T8 tube, 58 W, 150 cm | 5240 | 4000 | maker's data sheet |
| High-pressure sodium, 70 W | 5450 to 6300 | 1900 to 2100 | shop listings |
| High-pressure sodium, 150 W | 14400 to 16000 | 2000 to 2100 | shop listings |

We could not confirm figures for exit signs, small wall lamps or phone screens. Take them from a data sheet, or set them by eye against a lamp from this table.

A dirty cover eats a third, a dying tube more. [judgement] Write the reason next to the number.

How the engine converts [source]:
- Point light: candela = lumens / 12.57.
- Spot: candela = lumens / (2π × (1 − cos(outer angle))). **Narrowing the cone makes the middle brighter.** Use candela if you want to change the cone and keep the brightness.
- Nits depend on the size of the source. Bigger gets stronger.
- `SourceRadius` is 0 by default, which gives razor-sharp shadows and pinprick highlights. Give a bulb 3 cm, and use a rect light or a source length for a tube.

**Don't scale all lamps by a secret number.** Our test project used made-up strengths times 14 at manual EV 2.8, which equals the unscaled strengths at EV −1. [calculated] It looks good, but every new lamp is a guess, and no data sheet helps. Real lumens and a real EV cost nothing extra.

## Lumen in small rooms

Cost: about 8 ms at 1080p inside for the Epic setting on current consoles, about half of that for High. [docs]

### Why light leaks
Software tracing uses one merged distance field by default. The cells of its nearest level are `2 × 2500 cm / 252`, which is **about 20 cm within 25 m, 40 cm to 50 m**. [source, `LumenScene.cpp`, `GlobalDistanceField.cpp`]

Epic says walls should be 10 cm or thicker. [docs] That holds for a mesh's own field. With the merged field, a 10 cm wall is half a cell. People report leaks with 20 cm walls. [practice]

- Outside walls: 40 cm. If the plan has no room, put a plain solid box in the wall.
- A wall made of two thin skins with air between is the worst case. Fill it.
- Floors, ceilings and roofs too: let them run past the wall, not stop at it.
- Walls, floor and ceiling are separate meshes. Never one whole room, and never furniture joined to it. [docs]
- Closed solids only. A one-sided plane has no inside.
- `SkylightLeaking` stays at 0, its default. [source]
- Look at the view modes *Lumen Scene*, *Surface Cache* (pink gets no bounce) and *Global Distance Field*.

More detail with `r.Lumen.TraceMeshSDFs 1` (default 0 [source]) costs a lot where meshes overlap. [docs]

### Other limits
- A static mesh gets 12 cards by default. A twisted room in one mesh stays black in places. Cut it up. [docs]
- Small glowing objects light nothing reliably. Put a real lamp there, and keep the glow for the eye. [docs]
- World position offset doesn't exist for software tracing. [docs]
- Meshes smaller than about 10 cm make no cards. [source]
- Reflections get their own rays below roughness 0.4. [docs] Wet ground does, dry ground doesn't.
- Hardware tracing works on Linux with Vulkan on RTX cards. [docs] In our test area the picture was nearly the same as with software tracing. [tested] Use it for mirrors and shop windows.

## Shadows and many lamps

Every lamp near the player casts a shadow. A lamp without one shines through heads and walls. [tested] If you need a fill, keep its range under a metre and away from faces, and write it on a list.

Virtual shadow maps cost per lamp and per pixel the lamp covers. Keep `AttenuationRadius` as small as the light you see, cones narrow, and don't move things in front of many lamps.

**MegaLights.** Sources disagree on how finished it is. Epic's 5.8 notes call it ready for production. The 5.9 documentation page still has the label "experimental", and so does the setting's own tooltip. [docs] [source] 5.9 removed its software path: it needs hardware ray tracing. [docs] Lamps that overlap share a fixed number of samples, so it shows noise and smears where many meet. [docs] In our test area the lamps lost part of their light. [tested] Try it when you have dozens of shadowed lamps, and compare still pictures.

**Dark drops or blotches on a floor under a detailed model.** [tested] In our test project they came from the ray tracing copy of the mesh, its Nanite fallback, which was far rougher than the model. Lower that mesh's fallback relative error and look again. The setting is in `unreal-performance`'s `gpu-budget-and-settings.md`, under MegaLights.

## Fog

- Height fog defaults: density 0.02, falloff 0.2, volumetric distance 60 m. [source] Inside a building that is already visible haze.
- Our night street: density 0.016, falloff 0.03, volumetric distance 70 m, scattering 0.45. [tested]
- More scattering distribution (towards 0.9) shows beams only when you look at the lamp. 0.2 to 0.5 shows them from the side. [judgement]
- The grid is coarse: 8 pixels and 128 slices on Epic, 16 and 64 on High. [source, `BaseScalability.ini`] Thin beams flicker on High. Make the beam wider.
- Each lamp has its own volumetric strength. Leave it on for two or three per view and set the rest to 0.
- Fog lifts the darkest values. That is its best use: a dark man in front of grey haze keeps an outline.

## Wet ground

Water does three things: the colour gets darker, the surface smoother, the bumps flatter. After Lagarde [practice]:

```
porosity   = saturate((0.5 - gloss) / 0.4)          // gloss = 1 - roughness, only if you have no mask
darken     = lerp(1, 0.2, porosity * (1 - metallic))
colour     = dry_colour * lerp(1, darken, wet)
gloss_wet  = lerp(1, gloss, lerp(1, darken, 0.5 * wet))
normal     = lerp(normal_map, flat, water_level)     // 1 in a puddle
```
His gloss isn't exactly `1 - roughness` in Unreal, so adjust by eye. Use a mask for rough things that soak up nothing: rubber, leather, plastic.

- Puddles lie where the ground is low: dips, wheel tracks, gutters, below a broken pipe. Drive them from the height, never from noise alone.
- The edge of a puddle goes through *damp and dark* before *dry*. Without this ring it looks like a mirror laid on the road.
- Reflections need something to reflect. Put the lit window or lamp on the far side of the puddle from the camera.
- Nothing under a roof is wet, except in front of the door.

## Dark, but playable

A dark place works when the player sees shapes and not details.

1. **Figure against ground.** At each spot where an enemy can stand, something lighter is behind him: haze, a lit wall, wet ground.
2. **Pools of light with gaps.** A gap is a decision. No gap is longer than about five seconds of walking. [judgement]
3. **Never pure black in the playable space.** Check the histogram: less than 10 % of the pixels below 3 of 255, apart from the sky. [judgement]
4. **One main light per room.** A second only with a reason, and of another colour.
5. **The player is readable**: a thin edge from behind, made by placement, not by a lamp tied to him.
6. Test on a bad screen in a lit room, or multiply the picture by 0.7 and look again. Offer a brightness setting with a sample picture.

```python
# Reads a picture and tells how dark it is. Needs Pillow and numpy, no editor.
import sys, numpy as np
from PIL import Image
for f in sys.argv[1:]:
    y = np.asarray(Image.open(f).convert("L"), float)
    print(f, "black %.0f%%" % (100 * (y < 3).mean()), "blown %.1f%%" % (100 * (y > 252).mean()),
          "median %.0f" % np.median(y), "p95 %.0f" % np.percentile(y, 95))
```

## Colour

- Two colours and one signal. Night is blue-grey, people's lamps are yellow to orange, and the signal colour appears only where it means something.
- Let kelvin do the work: sodium at 2000 against sky light at 8000 and up gives the contrast, with no tint in the grade.
- Keep grading small. If it needs saturation under 0.8, the materials are too colourful. [judgement]
- Change the colour with the story beat: the rest room is the only warm one.
- Broken light tells more than no light: a tube that tries to start, with its sound and its glow failing together.

## Faults and causes

| You see | It is | Do |
|---|---|---|
| Blotches that crawl on a wall | Too few rays, or light from a small glowing thing | A real lamp instead of the glow, then *Final Gather Quality* 2 |
| Black patch on one mesh, also in mirrors | No cards there (pink in *Surface Cache*) | Cut the mesh up, or raise *Max Lumen Mesh Cards* |
| Brightness pumps | Automatic exposure with a wide range | Manual, or a range of 2 EV |
| A lamp has no effect | Units: 5 candela beside 50,000 lux | One system of units for the whole map |
| Shadow edges crawl near something that moves | Shadow pages drawn again each frame | Less wind and movement in the lamp's range |
| The glow is seen but lights nothing | Too dim for this exposure, or too small for Lumen | A real lamp beside it |

Views that show it: *Lumen Overview*, *Surface Cache*, *Mesh Distance Fields*, *Virtual Shadow Map*, *HDR (Eye Adaptation)*. `stat gpu` for the cost.

## Order of work

1. Exposure. 2. Sky or moon, very weak. 3. The main light of each room. 4. The guide lights. 5. Fog. 6. Fill, only where a figure disappears. 7. Grade. After each step one picture from the same five cameras, side by side with the last. Stop after three rounds without a clear gain and ask a person.
