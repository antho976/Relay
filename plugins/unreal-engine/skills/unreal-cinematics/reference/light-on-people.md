# Light on people in dark rooms

For light on rooms see `unreal-world`. This is about the face in the shot. Tags as in SKILL.md.

## What good looks like

You can tell where the light comes from. One side of the face is clearly brighter. The dark side still has shape. The eyes hold a small bright dot. The person stands out from what is behind. The skin has more than one colour in it: redder at ears, nose and cheeks, paler on the forehead.

What to expect: agents can reach this, because nearly all of it can be measured on a still. What stays hard is the mood of a light. Show the person two versions side by side.

## Ratios

Key is the main light, fill is what reaches the dark side. Two stops between key and fill is 4:1, three stops is 8:1. Low-key work usually sits between 4:1 and 8:1. [practice: film teaching texts; they count slightly differently, some add the fill to both sides]

| Scene | Fill under key | Edge light | Background behind the face |
|---|---|---|---|
| Warm talk at home | 1.5 to 2 stops | None, or the window | 1 to 2 stops under the face |
| Uneasy talk | 2.5 to 3 stops | Thin, cold | 2 to 3 under |
| Horror, hiding | 4 and more, or only one eye lit | From a real source behind | Near black, with one lighter shape to read the outline |
| Daylight through a small window | 2 | The window is the edge | Brighter than the dark side of the face |

[judgement, on top of the practice range]

**Measure on the finished frame, not from light values.** Bounce light and tone mapping change the ratio.

```python
# Skin check on a full-size frame. Boxes by hand: left, top, right, bottom.
import numpy as np
from PIL import Image
a = np.asarray(Image.open("frame.png").convert("RGB")).astype(float)
def lin(v): v = v / 255; return np.where(v <= .04045, v / 12.92, ((v + .055) / 1.055) ** 2.4)
def box(x0, y0, x1, y1):
    p = a[y0:y1, x0:x1].reshape(-1, 3)
    return p.mean(0), 100 * (p.max(1) >= 250).mean(), (lin(p) @ [.2126, .7152, .0722]).mean()
bright, dark = box(500, 310, 590, 420), box(290, 330, 390, 420)
print("bright cheek", bright[0].round(), f"{bright[1]:.0f}% clipped;", "dark cheek", dark[0].round())
print(f"on screen {np.log2(bright[2] / dark[2]):.1f} stops between the two sides")
```

The stops are those of the picture after tone mapping, so compare shots of one scene with each other, not with a light meter.

## Why skin looks like wax

Check in this order.

1. **A clipped colour channel.** One close-up of ours had an average cheek of red 252, green 174, blue 94. Red was at 250 or more on 85% of the cheek. Brightness was only 216 of 255 at most, so an exposure check said "fine". [tested] With red flat, all redness, pores and shading in the skin are gone. It looks painted orange. Likely cause: a very warm lamp as key with a warm grade on top. Fix to try first [judgement]: 3200 to 4000 K for the key on skin even if the lamp in the picture is warmer, let the background carry the warm colour, lower exposure by half a stop.
2. **No eye reflections, no small contrast.** One huge soft light from the front lights every pore from all sides. Move the key 40 to 60 degrees to the side and make it smaller.
3. **Skin shine is wrong.** Epic's guide to skin starts at roughness 0.4 and specular 0.35, with a texture that varies over the face. [docs] MetaHuman skin has this built in, so change it only for sweat, rain and dirt.
4. **Wrong detail level or streaming.** Blurry normal map. Force level 0 and prestream.
5. **The sharpening and blur steps of the picture.** Compare with temporal upscaling at 100% once, to know how much is lost at your play resolution. Skin light spreads in a screen-space pass that runs at half resolution by default (`r.SSS.HalfRes` 1). [source: PostProcessSubsurface.cpp] For close-ups try 0 and measure the cost.
6. **No light through thin parts.** Ears and fingers against a lamp should glow a little. That needs `bTransmission` on the light, off by default, with shadows on. [source: LightComponent.cpp]

## Eyes

An eye without a reflection looks dead at any quality. Make sure each key or a tiny extra light is mirrored in the eye: place it 20 to 45 degrees above eye height, near the camera side. For an extra eye light use a small rect light with `DiffuseScale 0` and only specular left, so it adds the dot and not the light. Both scales are ordinary properties of every light. [source: LightComponent.h] Check with a crop: the brightest pixel in the eye should be clearly above the white of the eye.

In deep fear you may drop the dot on purpose. Do it for one shot.

## Setting the lights

**Every face light has a source in the room.** Lamp, window, screen, fire. The extra light only continues it: same side, same colour, a bit closer. If the camera turns round, the light side changes with it, so check both sides of a talk: if his key comes from screen left, hers comes from screen right when the lamp stands between them.

**Size and distance decide softness.** A 45 × 30 cm rect light at 80 cm is soft on a face. At 3 m it is a spot. Near lights fall off fast, which is good: the face is lit and the wall is not. They also react strongly to movement. From 80 to 60 cm is nearly twice the light, because it goes with the square.

**Give it a short reach and doors.** Attenuation about 1.5 m, barn doors to keep it off the wall. A light whose reach ends before the face does nothing and gives no warning. [tested]

**Shadows on.** A light without shadows shines through heads: light in the mouth, on the far ear, white hair. [tested] If the budget is too small, drop a light rather than its shadow.

**Contact.** `ContactShadowLength` on the key helps for lashes, nose, collar and fingers on objects. Use it for the close-up only. Hair makes noise in it.

**Light the space, then the face.** With Lumen a white tablecloth, a letter or a wall just out of frame is a fill light that always fits. Real crews do it with boards. A board outside the frame must be a mesh that Lumen knows, so no smaller than about 10 cm. [source: r.LumenScene.SurfaceCache.MeshCardsMinSize]

### Lighting channels

They let a light hit only the person. They work for direct, dynamic light on opaque surfaces, and not on translucent ones except with forward shading. [source: LightComponent.h, PrimitiveComponent.h] Bounce light and reflections: we could not confirm that they follow the channel in every case. So:
- Good for a weak edge light on one person.
- Bad for a key. The person glows and their chair does not.
- Put face, body, clothes, hair and held things in the same channel, or the hands go dark.

## Exposure per shot

Use manual exposure in acted scenes, with a value per place and a correction per shot. Auto exposure in a dark room chases a lamp as soon as the camera turns. On an announced cut auto exposure jumps straight to its target, on an unannounced one it drifts. [source: PostProcessEyeAdaptation.cpp]

- Match skin, not the room. The bright side of the same face should sit within a third of a stop from shot to shot. Use the box code above.
- Dark skin and light skin in one frame: put the key nearer the darker person, or turn the lighter one away from it.
- Keep 1% of the frame really bright (a lamp, a window) and something really black. A dark scene with neither reads as fog.
- Look at it as the player does: on a normal screen in a lit room. An agent can at least check that the main thing in the frame stands 20 levels of 255 above what is around it. [judgement]

## Hands and small things in close-up

A light that is right for a face at 80 cm is far too strong for a hand at 25 cm. Our fingers came out as bright as the window while the metal between them stayed dull. [tested] Skin is matt and takes light from everywhere. Metal shows only what it mirrors.

- Lower the light on the hand by 1.5 to 2 stops against the face value.
- Give metal something to mirror: a bright card beside the camera, seen by the metal and not by the lens.
- Objects under about 10 cm get no Lumen surface cache. They are missing in bounce light and off-screen reflections and look black there. [source, docs] Raise `LumenSceneDetail` for the shot, or light them directly.
- Skeletal meshes have six rough cards round their rest pose, so hands and bodies bounce light badly. [docs]
- Fingers may touch the thing. They must not cover it. If it can't be read at a quarter of the size, turn the hand.

## Glass and clear plastic in the dark

Glass has no colour of its own. In front of a dark wall there is nothing to see. A bottle with a dark tint, 15% body and 90% rim nearly vanished in our film, though it was fine on a lit table. [tested] In order of use:

1. Move it, so its edge stands in front of something brighter.
2. Put a light behind and to the side. Photographers light the background and let the edges go dark, or the reverse.
3. Give it parts that aren't glass: label, cap, liquid, dust, wet drops.
4. Turn on better reflections on the front layer of translucent things: `LumenFrontLayerTranslucencyReflections` in post process for that shot. It is off by default. [source: Scene.cpp, FrontLayerTranslucency.cpp] Measure the cost.
5. For the shot of a hand packing it, swap to a material with more body.

## Lumen limits that hit small interiors

- Walls at least 10 cm thick, rooms built from separate walls, floor and ceiling. Thinner walls leak. [docs]
- Small glowing things don't light a room reliably. Add a real light. [docs]
- A lamp that switches on fades in through bounce light over several frames. Raise the update speed for that moment in post process (`LumenFinalGatherLightingUpdateSpeed`, `LumenSceneLightingUpdateSpeed`), then put it back. [docs]
- Screen-traced light disappears when its source leaves the frame. If the fill on a face changes while the camera moves, that is why. Use a real light.
- MegaLights made our small lamps lose their light. [tested] Compare a still with it on and off before you trust it.
