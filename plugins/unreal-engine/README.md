# Unreal Engine plugin for Relay

Turn this plugin on for a project and every agent Relay launches in it works as an Unreal Engine 5
developer. It is off by default; switch it on per project from the **Plugins** page or from the
plugin key on the project's row in the sidebar. Relay suggests it for any project whose root holds a
`.uproject`.

## What an agent gets

| Piece | Where it lands | When |
| --- | --- | --- |
| 16 Unreal skills | `.claude/skills/unreal-*/` and `.agents/skills/unreal-*/` in the project root and in every agent worktree (git-excluded), plus the provider homes for Codex | The moment you switch the plugin on, including for agents already running |
| Working rules (`instructions.md`) | The agent's session brief, injected into its system prompt | Every start, wake and resume |
| `unreal` MCP server (26 tools) | `.relay/relay.mcp.json` for Claude Code, `--config mcp_servers.unreal.*` for Codex | Every start, wake and resume |

**Where agents work.** An Unreal editor has one project open, so with the plugin on, a new
agent starts in the project's main checkout (the one your editor opens) instead of its own git
worktree. Live editor tools also refuse to act when the editor has a different copy of the project
open, and one agent drives the editor at a time (the others get a clear "busy" answer and do
offline work). To give an agent its own worktree anyway, create the session with `"worktree": "new"` in
`session.create` (bus, CLI or MCP) and keep it to C++ and config work.

Switching the plugin off removes its skill folders from every checkout and leaves it out of the next
launch. Folders you wrote yourself, or skills your repository checks in, are never touched.

## Skills

Every line that could be wrong carries a tag: **[tested]** measured in a real project, **[source]** read in the 5.9 source,
**[docs]** the maker's documentation, **[practice]** studios and published studies, **[judgement]** an opinion. Versions older than 5.9 work too, but check names.

| Skill | Covers |
| --- | --- |
| `unreal-animation` | Movement that looks alive without motion capture: text-to-motion models, gestures, blending, held things, rigs, IK, retargeting, and measuring what can't be watched |
| `unreal-cinematics` | Scenes in the running game and in Sequencer: shots, cuts, faces, eyes, hair, light on people, sound against picture |
| `unreal-world` | Places: layout, metrics, dressing, light, weather, Landscape, PCG, World Partition, imports from Blender |
| `unreal-gameplay` | Design and fights: game feel, weapons, enemies and their AI, fear, checkpoints, balance, playtests |
| `unreal-ui` | Game UI: what to show, readability, UMG, CommonUI, MVVM, focus and gamepad, accessibility, cost |
| `unreal-performance` | Frame and memory budgets with measured costs, profiling, Lumen, Nanite, shadows, hair, streaming |
| `unreal-pipeline` | Working without a screen: off-screen editor, Python, the engine's agent toolsets, building, packaging, tests, filming, git and LFS |
| `unreal-narrative` | Story structure, plain dialogue, quests, barks, story state, localization |
| `unreal-audio` | MetaSounds, attenuation, concurrency, mixes, music, voices |
| `unreal-materials-vfx` | Materials, instances, textures, Niagara, material scripting |
| `unreal-fundamentals` | Project layout, modules and targets, reflection, GC, actors, assets and references, config, naming |
| `unreal-cpp` | Specifiers, containers, strings, delegates, timers, logging, subsystems |
| `unreal-blueprints` | The split with C++, data assets and tables, Blueprints from scripts and toolsets |
| `unreal-gameplay-framework` | GameMode, controllers, characters, Enhanced Input, cameras, spawning, saving, travel |
| `unreal-gas` | Gameplay Ability System |
| `unreal-multiplayer` | Replication, RPCs, ownership, prediction, sessions, testing with several players |

### Coming from version 1

`unreal-animation-verification` is now part of `unreal-animation`; `unreal-level-environment` is `unreal-world`; `unreal-ui-umg` is `unreal-ui`;
`unreal-game-design` and `unreal-ai` are `unreal-gameplay`; and `unreal-editor-automation`, `unreal-build-packaging`, `unreal-testing-debugging` and
`unreal-source-control` are `unreal-pipeline`. `unreal-cinematics` is new.

## Documentation

- [Setup](docs/setup.md) — what to enable in Unreal so the live tools work.
- [MCP tools](docs/mcp-tools.md) — every `unreal` tool, its arguments and what it returns.
- [Agent workflow](docs/agent-workflow.md) — how an agent should approach a game task end to end.
