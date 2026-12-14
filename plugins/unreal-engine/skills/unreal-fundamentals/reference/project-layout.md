# Project layout, modules, targets and plugins

Checked against the 5.9 source. [source] = read there.

## Folders and files

| Path | What it is | Commit? |
|---|---|---|
| `<Project>.uproject` | JSON: engine version, modules, plugins | Yes |
| `Source/` | C++ modules and `*.Target.cs` | Yes |
| `Content/` | Assets, plus `__ExternalActors__/` and `__ExternalObjects__/` for one file per actor | Yes, with Git LFS or Perforce |
| `Config/` | `Default*.ini`, platform subfolders | Yes |
| `Plugins/` | Project plugins | Yes |
| `Build/` | Icons, manifests, packaging resources | Yes |
| `Saved/` | Logs, autosaves, one user's config, crash reports, save games, screenshots | No |
| `Intermediate/`, `Binaries/`, `DerivedDataCache/` | Build output and caches | No |
| `*.sln`, `.vscode/`, `*.code-workspace`, `Makefile` | Generated project files | No |

Deleting `Intermediate/` and `Binaries/` fixes some stale-build problems and costs a full rebuild. Ask first.

```
Source/
  MyGame.Target.cs
  MyGameEditor.Target.cs
  MyGame/
    MyGame.Build.cs
    MyGame.h / MyGame.cpp   (module implementation)
    Public/  Private/       (optional split)
  MyGameEditor/             (optional module for the editor only)
    MyGameEditor.Build.cs
```

## `.uproject`

```json
{
    "FileVersion": 3,
    "EngineAssociation": "5.9",
    "Modules": [
        { "Name": "MyGame", "Type": "Runtime", "LoadingPhase": "Default" },
        { "Name": "MyGameEditor", "Type": "Editor", "LoadingPhase": "Default" }
    ],
    "Plugins": [
        { "Name": "PythonScriptPlugin", "Enabled": true, "TargetAllowList": [ "Editor" ] }
    ]
}
```
- `EngineAssociation` is a version for an installed engine, a GUID for a registered source build, or empty. Don't change it unless asked.
- No `Modules` means the project is Blueprint only. Adding C++ by hand takes all of: module folder, `.Build.cs`, module `.cpp`, both targets, the `.uproject` entry. Tools > New C++ Class does it in one go.

## Module types

| Type | Loaded in [source: ModuleDescriptor.h] |
|---|---|
| `Runtime` | Everything except programs |
| `RuntimeNoCommandlet` | The same without commandlets |
| `RuntimeAndProgram` | Everything, programs too |
| `CookedOnly` | Cooked games only |
| `UncookedOnly` | Uncooked only: custom Blueprint nodes (`UK2Node`) go here |
| `Developer` | Deprecated. Use `UncookedOnly` or `DeveloperTool` |
| `DeveloperTool` | Targets with `bBuildDeveloperTools` |
| `Editor` | The editor. Everything that needs `UnrealEd` |
| `EditorNoCommandlet`, `EditorAndProgram` | Variants of it |
| `Program` | Programs only |
| `ServerOnly` | Everything except dedicated clients |
| `ClientOnly` | Everything except dedicated servers |
| `ClientOnlyNoCommandlet` | Editor and client, not commandlets |

## Loading phases

In order: `EarliestPossible`, `PostConfigInit`, `PostSplashScreen`, `PreEarlyLoadingScreen`, `PreLoadingScreen`, `PreDefault`, `Default`, `PostDefault`, `PostEngineInit`, `None`. Use `Default`. Modules with their own shader folder need `PostConfigInit`. Blueprint node modules usually need `PreDefault`, so that the nodes exist before Blueprints load [practice].

## `.Target.cs`

```csharp
using UnrealBuildTool;

public class MyGameTarget : TargetRules
{
    public MyGameTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;                                         // Editor in MyGameEditor.Target.cs
        DefaultBuildSettings = BuildSettingsVersion.V8;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
        ExtraModuleNames.Add("MyGame");
    }
}
```
- The class is the file name without `.Target.cs` plus `Target`. "Unable to find target" usually means they differ.
- Values as in the 5.9 templates. Pin them, both targets alike. `Latest` changes meaning with every engine update and can break the build [source: TargetRules.cs].

| Engine you come from | What changes [source: TargetRules.cs] |
|---|---|
| Include order `Unreal5_1` to `Unreal5_6` | Unsupported in 5.9 |
| Include order `Unreal5_7` | Deprecated, gone in 5.10 |
| Settings `V5` (5.4) | Format strings are checked |
| `V6` (5.7) | Undefined preprocessor names are errors |
| `V7` (5.8) | Missing returns, dangling references, unreachable code and bad function casts are errors |
| `V8` (5.9) | Folders called `Tests` are no longer compiled unless `IncludeTestsFolder` or the module's `bForceIncludeTestsFolder` is set |

After an engine update raise one step at a time and fix what the compiler says.

An installed engine builds `Game` and `Editor` for your platform. A dedicated server target needs a source build: `InstalledPlatformConfigurations` in `BaseEngine.ini` lists only Editor and Game [source].

## `.Build.cs`

```csharp
using UnrealBuildTool;

public class MyGame : ModuleRules
{
    public MyGame(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput"
        });
        PrivateDependencyModuleNames.AddRange(new string[] { "UMG", "Slate", "SlateCore" });

        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.Add("UnrealEd");   // only for code inside #if WITH_EDITOR
        }
    }
}
```
- **Public**: modules whose headers show up in your public headers. Everything else is **private**.
- Names people miss: `EnhancedInput`, `UMG`, `AIModule`, `NavigationSystem`, `GameplayTasks`, `GameplayTags`, `GameplayAbilities`, `Niagara`, `PhysicsCore`, `NetCore`, `DeveloperSettings`, `AssetRegistry`, `LevelSequence`, `MovieScene`, `AnimGraphRuntime`, `EditorSubsystem` (editor), `UnrealEd` (editor).
- `CppStandard` is C++20 by default. `IWYUSupport` is `Full` by default, `bEnforceIWYU` is gone [source: ModuleRules.cs].

## Module implementation

```cpp
// MyGame.cpp: exactly one primary game module per project
#include "MyGame.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, MyGame, "MyGame");

// any other module; FDefaultModuleImpl will do when nothing happens at startup
class FMyGameEditorModule : public IModuleInterface
{
public:
    virtual void StartupModule() override {}
    virtual void ShutdownModule() override {}
};
IMPLEMENT_MODULE(FMyGameEditorModule, MyGameEditor);
```
The second argument has to be the module's name.

## `.uplugin`

```json
{
    "FileVersion": 3,
    "Version": 1,
    "VersionName": "1.0",
    "FriendlyName": "My Tools",
    "Category": "Other",
    "CanContainContent": true,
    "Modules": [
        { "Name": "MyTools", "Type": "Runtime", "LoadingPhase": "Default" },
        { "Name": "MyToolsEditor", "Type": "Editor", "LoadingPhase": "Default" }
    ],
    "Plugins": [ { "Name": "EnhancedInput", "Enabled": true } ]
}
```
- `Plugins/MyTools/Source/MyTools/MyTools.Build.cs`, content in `Plugins/MyTools/Content/`, mounted at `/MyTools/`.
- Plugin modules don't go into `ExtraModuleNames`. Turning the plugin on is enough.
- A plugin's own config is `Config/Default<PluginName>.ini`. `Base<...>.ini` there is deprecated since 5.8 [source: ConfigHierarchy.h].
- `PluginToolset.CreatePlugin` and `AddPluginDependency` write these files for you [source].

## Where the game writes

| What | Where |
|---|---|
| Log | `Saved/Logs/<Project>.log`, older runs as `<Project>-backup-<date>.log` |
| Crashes | `Saved/Crashes/` |
| Save slots | `Saved/SaveGames/<Slot>.sav` in the editor and in development builds |
| User settings | `Saved/Config/<Platform>Editor/` (`LinuxEditor`, `WindowsEditor`), `Saved/Config/<Platform>/` in games |

## Building

- `ue_build` builds the Editor target, host platform, `Development`. Close the editor first: it has the libraries open and won't see new reflected types before a restart.
- Configurations: `Debug`, `DebugGame` (engine optimized, your code not), `Development`, `Test`, `Shipping`.
- Live Coding exists for Windows x64 only. On Linux and Mac every change is a build and a restart [source: TargetRules.cs, `bWithLiveCoding`].
- Command lines, packaging and common build errors: `unreal-pipeline`.
