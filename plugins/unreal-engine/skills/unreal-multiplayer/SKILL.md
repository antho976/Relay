---
name: unreal-multiplayer
description: Unreal Engine 5.9 networking - authority and roles, property replication, RPCs, ownership and relevancy, update rates, dormancy, Push Model and Iris status, movement prediction, sessions and Online Subsystems, testing with several players from a script, lag emulation, dedicated servers. Use for any replicated gameplay, co-op, PvP, lobby, desync or a thing that works on the server and not on the client.
---

# Multiplayer and replication

Names and signatures were read in the 5.9 source. [source] = read in the engine, [judgement] = our opinion. Nothing here was run in
5.9 by us.

`reference/replication-cookbook.md` has the code: OnRep, RPCs, FastArray, Push Model, dormancy, subobjects, sprint in the movement
component. Read it before you write replicated code. Related: `unreal-gas`, `unreal-gameplay-framework`, `unreal-cpp`,
`unreal-pipeline` (server builds).

One server owns the truth. Clients ask, the server decides, the state comes back. Decide before the first class whether the game will
ever be online: adding it later means rewriting nearly all gameplay. [judgement]

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_build,mcp__unreal__ue_play,mcp__unreal__ue_run_tests,mcp__unreal__ue_console,mcp__unreal__ue_log,mcp__unreal__ue_profile`.

| Tool | What it gives you |
|---|---|
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_console` | one console command or variable |
| `ue_log` | the editor's or game's log, filtered |
| `ue_profile` | frame, game, draw and GPU times while the game runs |

## What exists where

| Class | Server | Owning client | Other clients |
|---|---|---|---|
| GameMode | yes | no | no |
| GameState, PlayerState | yes | yes | yes |
| PlayerController | yes | own | no |
| Pawn | yes | yes | if relevant |
| Widgets, HUD | only a listen host | own | no |

So `GetGameMode()` is null on a client. Shared state goes in GameState, public state of a player in PlayerState, private state in the
controller or with `COND_OwnerOnly`.

Roles: `ROLE_Authority` (server), `ROLE_AutonomousProxy` (your pawn on your machine), `ROLE_SimulatedProxy` (everybody else).
`HasAuthority()` is also true on a client for actors it spawned alone. "Is this my player?" is `IsLocallyControlled()`.

## Properties

`bReplicates = true`, `UPROPERTY(Replicated)` or `ReplicatedUsing = OnRep_X`, and a line in `GetLifetimeReplicatedProps` with `Super` first.

- Only server to client, only changed values, only the last value. Not a queue: use a counter, a FastArray or an RPC for events.
- A C++ `OnRep_` runs **only on clients**. The host has to call the same reaction by hand. A Blueprint RepNotify runs on both.
- An `OnRep_` can run before `BeginPlay`, and before an actor it points to has arrived. Expect null, then a second call.
- The order between two actors is not certain.
- `COND_InitialOnly`, `COND_OwnerOnly`, `COND_SkipOwner`, `COND_SimulatedOnly`, `COND_Custom`, `COND_Dynamic` and others are in
  `CoreNetTypes.h`. `REPNOTIFY_Always` fires even when the value did not change.

## RPCs

| Called on | Server RPC | Client RPC | NetMulticast |
|---|---|---|---|
| Server | runs here | runs on the owner | here and on all relevant clients |
| Owning client | runs on the server | runs here | only here |
| Other client | **dropped without an error** | runs here | only here |

- A client can call a Server RPC only on what it owns: controller, pawn, PlayerState, and actors whose `Owner` leads to them. A door isn't.
  Send the request through the pawn.
- `Reliable` for rare things that must arrive. In Tick it fills the buffer and the player is disconnected.
- Multicast only for looks. Who joins later never gets it: an open door is a property.
- Unreliable multicasts are cut to 2 per function per net update (`net.MaxRPCPerNetUpdate`). The third shot of a burst in one update
  makes no sound. Put a counter in a property, or send one multicast with an array. [source: DataReplication.cpp]
- `_Validate` returning false **kicks the player**. Only for impossible values, never for "no ammo".

## Relevancy, rates, dormancy

- An actor reaches a client within 150 m (`NetCullDistanceSquared` 225,000,000), or with `bAlwaysRelevant`, `bOnlyRelevantToOwner`. Out of range
  the client's copy is destroyed and later made again: don't keep raw pointers.
- Rates a second: actors and pawns 100, PlayerState 1, floor 2. Change with `SetNetUpdateFrequency`, `SetMinNetUpdateFrequency`,
  `SetNetCullDistanceSquared`; direct access is deprecated since 5.5. Pickups need 2 to 10. `ForceNetUpdate()` after an important change.
- Dormancy for doors and chests: `DORM_Initial`, and `FlushNetDormancy()` **before** the change. Forgotten, the change never arrives.

## Push Model and Iris: both off

**Push Model**: marks changed properties instead of comparing all of them. In 5.9 it is compiled into the editor only. A game or server needs
`bWithPushModel = true` in its Target.cs, which needs a unique build environment, so an engine built from source. At runtime `Net.IsPushModelEnabled`
is off by default. Without it the code still works, by comparing. Write it only when a profile shows the server spending its time there. [source]

**Iris**, the newer replication system, is **not the default in 5.9**. The plugin is Beta and off, `net.Iris.UseIrisReplication` is 0. [source]
1. Enable the plugin `Iris`.
2. `SetupIrisSupport(Target);` in the Build.cs of modules with own serializers or fast arrays.
3. `[SystemSettings]` `net.Iris.UseIrisReplication=1`, or `-UseIrisReplication=1` for one run.

There is no `bUseIris` in Target.cs: that line from older guides breaks the build. Properties and RPCs stay the same. Own `NetSerialize` code needs a
serializer for Iris, and `IsNetRelevantFor` is replaced by filters in `[/Script/IrisCore.ObjectReplicationBridgeConfig]`. Never switch as a side effect
of another task. The Replication Graph plugin is Beta too.

## Movement

- `ACharacter` with `UCharacterMovementComponent` predicts on the client and is corrected by the server. Drive it with `AddMovementInput`. Never set
  the location of your own pawn on a client.
- A speed that changes on one side only gives **rubber-banding**. Sprint, aim-walk and the like belong into the saved move: cookbook, section 8.
- Other actors: `SetReplicateMovement(true)`, smooth but not predicted. Physics: `EPhysicsReplicationMode`.
- Montages reach others through `ACharacter::PlayAnimMontage` plus your own multicast, or through the GAS task.
- Mover is still experimental in 5.9. The movement base in `CharacterMovementComponent` changed in 5.8 from a component to
  `FMovementBaseInterfaceData`: `GetMovementBase` is deprecated. [source]
- `p.NetShowCorrections 1` draws each correction.

## Spawning

Replicated actors are spawned on the server only. Spawning on both gives two. For a fast feel the shooter also gets a local copy for the eyes that
doesn't replicate. `Destroy()` on the server removes it everywhere.

UObjects inside an actor: `bReplicateUsingRegisteredSubObjectList = true` (off by default) and `AddReplicatedSubObject`. Don't write `ReplicateSubobjects`
as well.

## Sessions and travel

- Direct: `open Map?listen`, then `open 192.168.1.10` on the other machine, port 7777.
- `Online::GetSessionInterface(World)` (Build.cs `OnlineSubsystem`, `OnlineSubsystemUtils`): `CreateSession`, travel with `?listen`; the other side
  `FindSessions`, `JoinSession`, `GetResolvedConnectString`, `ClientTravel`. Bind the delegates first and clear them in the callback.
- `[OnlineSubsystem] DefaultPlatformService=Null` for LAN. `OnlineSubsystemNull` is on by default; Steam, `SteamSockets`, EOS and Online Services are off.
- Steam doesn't work inside the editor: test as separate games.
- `bUseSeamlessTravel` keeps the connections over a map change. In the editor it needs `net.AllowPIESeamlessTravel 1`. [source]
- CommonUser comes with the Lyra sample, not with the engine.

## Test with several players, without the human

**In the editor**, from Python. It works on a copy, so the person's own play settings stay as they are. [source: LevelEditorSubsystem.h]
```python
import unreal
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
s = les.get_play_settings()
s.set_editor_property("play_net_mode", unreal.PlayNetMode.PIE_CLIENT)     # a server in the background, all windows are clients
s.set_editor_property("play_number_of_clients", 2)
s.set_editor_property("run_under_one_process", True)
les.editor_request_begin_play_with_settings(s)
```
`EditorAppToolset.StartPIE` has no net mode. By hand: the three dots next to Play > Net Mode.

**As separate processes**, closer to the truth, and the way for sessions. The editor binary does all three, no server build needed:
```sh
UnrealEditor Game.uproject /Game/Maps/Arena -server -log -unattended -nosound
UnrealEditor Game.uproject 127.0.0.1 -game -RenderOffscreen -ResX=640 -ResY=360 -nosound -log -PktLag=120 -PktLoss=3
```
Each one takes the memory of an engine: see `unreal-performance` and don't start four.

Always test as **client**. A listen host has authority, and so hides most bugs. Always with bad lines: `NetEmulation.PktEmulationProfile Bad` (`Average`,
`BufferBloat`), or `NetEmulation.PktLag 150`, `NetEmulation.PktLoss 5`, `NetEmulation.Off`.

Look: `stat net`, `log LogNet Verbose`, `LogRep`, `LogNetPlayerMovement`, and Networking Insights with `-trace=net -NetTrace=1`.

## Dedicated server

An installed engine (from the launcher or a binary download) **can't build server targets**: "targets are not currently supported from this engine
distribution". For a real server you need an engine built from source. Until then `-server` as above runs your game's server code. The target
file and packaging are in `unreal-pipeline`. Keep effects, sound and UI out with `IsNetMode(NM_DedicatedServer)`.

## Symptoms

| You see | Cause |
|---|---|
| Works for the host only | Logic behind authority, state not replicated, or only tested as listen server |
| Server RPC never arrives | The caller doesn't own the actor, or called before possession |
| Old value on the client | No `DOREPLIFETIME`, no `Super`, dormant, out of range |
| `OnRep_` silent | Set on the client, or the value did not change |
| Host sees no effect, clients do | C++ `OnRep_` doesn't run on the server |
| Rubber-banding | Speed or position changed outside the saved move |
| Late joiner sees a closed door | Sent as multicast |
| Null in `OnRep_` | The other actor isn't there yet |
| Disconnect, reliable buffer overflow | Reliable RPC in Tick |
| Two of everything | Spawned on both sides |
| Wrong player's UI | `GetPlayerController(0)` on a listen server |

## Check before you finish

- [ ] Two clients, `PIE_CLIENT`, profile Bad: all windows show the same.
- [ ] A third player joins after the change and sees the present state.
- [ ] The host shows the same effects as a client.
- [ ] No reliable RPC each frame. No errors in `LogNet`.
- [ ] You said what was tested in the editor only, and what with separate processes.
