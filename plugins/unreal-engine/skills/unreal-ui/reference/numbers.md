# Numbers for game UI

Tags are defined in `sources.md`. Nothing here was measured in a run.

## Text size

| Figure | Value | Tag |
|---|---|---|
| UMG and Slate font size | Points. Pixels = size x 96 / 72 at scale 1, so 24 is 32 px | [source] SlateFontInfo.h, FontCacheFreeType.cpp |
| Console body text | 26 px body height at 1080p, 52 px at 4K | [docs] XAG 101 |
| PC body text | 18 px body height at 1080p, 36 px at 4K | [docs] XAG 101 |
| The same at 1440p | About 35 px and 24 px | [judgement] times 4/3 |
| Player setting | Up to 200 % | [docs] XAG 101 |
| Letters inside button icons | The same minimum | [docs] XAG 101 |

Body height is not the em, so treat the font size in pixels as close to it, not equal. A 10-point label is about 13 px at 1080p: under the PC floor.

**UI scale.** Shortest Side: 0.444 at 480 px, 0.666 at 720, 1.0 at 1080, 8.0 at 8640, straight between them [source, `BaseEngine.ini`]. At 1440p it is 1.333.

## Viewing distance

Computed from the size of a 16:9 screen [judgement].

| Screen | Distance | Resolution | One pixel | A 24 px line |
|---|---|---|---|---|
| 65 in | 3.0 m | 1080p | 0.86 arcmin | 0.34 deg |
| 65 in | 3.0 m | 1440p | 0.64 arcmin | 0.26 deg |
| 65 in | 2.5 m | 1080p | 1.03 arcmin | 0.41 deg |
| 27 in | 0.6 m | 1440p | 1.34 arcmin | 0.54 deg |
| 27 in | 0.6 m | 1080p | 1.78 arcmin | 0.71 deg |

The same text is half as big on the sofa as on the desk. That is why console text is larger.

## Contrast

| Figure | Value | Tag |
|---|---|---|
| Body text | 4.5 to 1 | [docs] WCAG 2.2, 1.4.3 |
| Large text (18 pt, or 14 pt bold) | 3 to 1 | [docs] WCAG 2.2, 1.4.3 |
| Parts of controls and graphics | 3 to 1 | [docs] WCAG 2.2, 1.4.11, seen only in a caption |

Contrast of two colour constants is only a start. A bright sky behind the text decides the real ratio. Measure the capture.

## Subtitles

| Figure | Value | Tag |
|---|---|---|
| Time per event | 5/6 s to 7 s | [docs] Netflix Timed Text Style Guide |
| Rows | 2 at most | [docs] same |
| Reading speed, adult English | 20 characters a second; 17 for children | [practice] secondary, citing Netflix |
| Row length, English | 42 characters | [practice] same |
| BBC | 160 to 180 words a minute | [practice] secondary; their conversions to characters disagree (13 to 17 a second) |
| Options in one large game | Size 3 steps, background 3, colour 5, speaker names on or off | [practice] Naughty Dog |

A game player also watches the scene. Aim lower than 20 characters a second where you can, about 15 [judgement].

## Flashing and motion

| Figure | Value | Tag |
|---|---|---|
| Flashes | 3 a second at most | [docs] WCAG 2.3.1 |
| Saturated red | A stricter test of its own | [docs] WCAG 2.3.1 |
| Small areas | Can pass where a large one fails | [docs] WCAG 2.3.1 |
| CommonUI stack transition | 0.4 s by default. 0.1 to 0.2 s feels quick | [source] CommonActivatableWidgetContainer.h; [judgement] |
| CommonUI hold action | 0.75 s by default | [source] CommonInputBaseTypes.h |
| Threat arrows | About 1 s, then a 0.5 s fade | [practice] a Halo 3 HUD spec on a personal site |

## Colour vision

| Type | Males | Females | Tag |
|---|---|---|---|
| Deuteranope (green) | 7 % | 0.4 % | [source] tooltips in RenderingCommon.h |
| Protanope (red) | 2 % | 0.01 % | [source] same |
| Tritanope (blue) | 0.0003 % | | [source] same |

## Engine defaults

| Setting | Default | Tag |
|---|---|---|
| `Slate.EnableGlobalInvalidation` | off | [source] SlateCoreClasses.cpp |
| `Slate.Contrast` | 1 | [source] SlateCoreClasses.cpp |
| `r.DebugSafeZone.Mode`, `.TitleRatio`, `.OverlayAlpha` | 0, 1.0, 0.2 | [source] HUD.cpp, GenericApplication.cpp |
| Retainer box with `PhaseCount` 2 | Draws every other frame | [source] RetainerBox.h |
| Invalidation boxes, one forum report | Slate tick from about 5 ms to 3.5 ms | [practice] anecdote |
| Frame at 30, 60 and 120 fps | 33.3, 16.7 and 8.3 ms for everything | arithmetic |

## Fonts in the engine

Roboto (Apache 2.0, `Source/ThirdParty/Licenses/ROBOTO_License.txt`) and DroidSansMono (`Content/Slate/Fonts`; its licence was not found there) [source].
