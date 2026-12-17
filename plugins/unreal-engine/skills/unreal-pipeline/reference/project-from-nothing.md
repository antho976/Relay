# A new project, or C++ for one that has none

The engine makes a project only through a window. `scripts/new_project.py` does the same copy, renames and settings as its New Project dialog [source: `GameProjectUtils.cpp`], without one. All of this page ran on 5.9.0 [tested].

```bash
python3 scripts/new_project.py --list                                   # engines and templates
python3 scripts/new_project.py Hero --template TP_ThirdPerson           # C++, into this folder
python3 scripts/new_project.py Arena --template TP_ThirdPersonBP --variant Combat --into arena
python3 scripts/new_project.py --add-cpp arena/Arena.uproject           # a C++ module for a Blueprint project
```
The `.uproject` lands in the folder you stand in, or in `--into DIR`: the root of the repository is the right place. `--engine DIR` for another engine than the newest. It overwrites nothing.

| The game | Start from |
|---|---|
| Seen from behind, on foot | `TP_ThirdPerson`, with a fight, a platformer and a side scroller in `Variant_*` |
| Through his eyes | `TP_FirstPerson`, with a shooter and a horror game |
| From above, many units | `TP_TopDown`, with strategy and twin stick |
| Driving | `TP_VehicleAdv` |
| Anything else | `TP_Blank`, and build the rest |

Take the C++ one when agents will work on it: text can be read, compared and merged, a Blueprint can't. It holds every variant; the Blueprint one (`...BP`) has only the one you name with `--variant`, and `--add-cpp` gives it a module afterwards.

## The first ten minutes
1. `ue_build`. A C++ project doesn't open before it was built once; a Blueprint one needs no build. The first start of either takes minutes (shaders).
2. `git init`, `git lfs install`, then `.gitattributes` from `gitattributes-template.md` **before the first `git add`**: an asset that went in without LFS stays in the history at full size. `.gitignore` is already there.
3. `ue_editor launch`, then `ue_play` with a key and an `expect`. The templates walk and jump as they are, so a failure here is the setup and not your code.
4. Commit. Now you have a state that works to compare with.

Own content goes into `/Game/<Project>/`, not among the template's folders: so you can throw theirs away later. The template's C++ classes are named after the project (`AHeroCharacter`): derive from them or change them, both are fine.

## What you will meet
- `ue_assets audit` in an untouched template finds a few missing references. They are Epic's own and do no harm.
- `TP_Blank` has no player that walks and an almost empty map: a GameMode and a Character come first (`unreal-gameplay-framework`).
- Renaming a project afterwards breaks paths in `Config` and `Source`. Choose the name now: at most 20 letters, digits and `_`, a letter first.
