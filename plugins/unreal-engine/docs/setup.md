# Setting up Unreal for the Relay plugin

Nothing in the project needs to change. Agents build, read logs and look up the engine's C++ from the checkout, and for
everything else they start an editor of their own with `ue_editor launch`: no window on your screen, one per checkout, with
the plugins and the server it needs switched on for that run only.

## No project yet

Ask an agent in an empty folder for a new game, and say which kind (third person, first person, top down, driving). It makes
one from the engine's own templates, without opening a window.

## The engine

It is found from the `.uproject`'s `EngineAssociation`: a running editor, the project's log, a source tree around the
project, `Install.ini` (`~/.config/Epic/UnrealEngine/` on Linux, `~/Library/Application Support/Epic/UnrealEngine/` on macOS),
then the usual folders (`~/UnrealEngine`, `~/UnrealEngine-<version>`, `/opt/UnrealEngine`,
`/Users/Shared/Epic Games/UE_<version>`, `C:/Program Files/Epic Games/UE_<version>`). Anywhere else: set **`UE_ROOT`** to the
folder that holds `Engine/`, in the environment Relay's engine is started from.

An engine takes 8 to 12 GB of memory and 5 to 7 GB on the graphics card, so agents wait for a turn on the machine.

## When agents should work in the editor you have open

1. Ask an agent for `ue_editor check` with `fix: true`, or do it by hand: enable *Remote Control API*, *Python Editor Script
   Plugin* and *Editor Scripting Utilities*, and under *Project Settings → Plugins → Remote Control* turn on the web server's
   auto-start and remote Python. `fix` writes the same into the `.uproject` and `Config/DefaultRemoteControl.ini`. That file is
   shared: once committed, every teammate's editor takes unauthenticated Python on localhost. Agree on it first, or set a passphrase.
2. Restart the editor.
3. `fix` also turns off *Use Less CPU when in Background*, without which the editor barely ticks behind another window and
   animation previews come out late.

The tools refuse to act on an editor that has another copy of the project open. Your editor answers on port 30010.

## Security

The Remote Control server runs any Python it is sent. Keep it on localhost, which is the default.

## Environment variables

| Variable | Meaning |
| --- | --- |
| `UE_PROJECT` | Path of the `.uproject` to use instead of searching the checkout |
| `UE_ROOT` | Engine folder (the one holding `Engine/`) |
| `UE_REMOTE_CONTROL_URL` | An editor at another address |
| `UE_REMOTE_CONTROL_PASSPHRASE` | Sent as the `Passphrase` header |

Agents inherit these from the Relay engine's environment.
