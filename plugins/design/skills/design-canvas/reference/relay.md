# Relay's own window, ready to place

For a screen of Relay itself. These parts are in every design: place them like a part you named
(`<relay-window …>`), with nothing to define first. They draw Relay's v5 window as it is built
(near-black ground, one page card, 13 px Geist), as plain nodes you can change afterwards. A
part you name yourself under one of these names takes its place in that design.

| Part | What a use may say | Holds |
| --- | --- | --- |
| `relay-window` | `title` | the sidebar, the page and a panel, left to right. 1440 by 900 with the title bar |
| `relay-sidebar` | `status` ("Nothing running"), `lamp` (its dot: `#3FCF8E` working) | `relay-nav` rows, then `relay-project` groups |
| `relay-nav` | `icon`, `label`, `tone` (the icon's colour) | |
| `relay-project` | `label` | its `relay-chat` rows |
| `relay-chat` | `title` | |
| `relay-page` | | the page's content: a chat, Library, Settings |
| `relay-said` | | what the person wrote, as words |
| `relay-work` | `label` ("Read 3 files, edited 1 file · 33 s") | |
| `relay-field` | `hint` ("Reply"), `model` ("Fable · High") | keys left of the model's name |
| `relay-panel` | | the tab strip, then the tab's content. 656 wide |
| `relay-tab` | `icon`, `label` | |
| `relay-key` | `icon`, `tone` | a 28 px icon key |

The one selected (a nav row, a chat, a tab) says `fill=#242424 color=#EDEDED`. Relay's colours,
for what you draw in a page: ground `#070707`, page `#0F0F0F`, card `#171717`, control
`#1C1C1C`, selected `#242424`; ink `#EDEDED`, `#A8A8A8`, `#8E8E8E`; edges `#FFFFFF12` and
`#FFFFFF24`; live `#3FCF8E`, held `#F0666A`, waiting `#E5B454`. The accent is the person's own
and marks only what waits on them.

```text
<relay-window id=chat name="Chat · desktop" title="Tidy the wire module">
  <relay-sidebar>
    <relay-nav icon=plus label="New chat" tone=#EDEDED/>
    <relay-nav icon=layers label=Library/>
    <relay-nav icon=note label=Notes/>
    <relay-nav icon=puzzle label="Skills and rules"/>
    <relay-project label=relay>
      <relay-chat title="Tidy the wire module" fill=#242424 color=#EDEDED/>
      <relay-chat title="Why does the sidebar repaint?"/>
    </relay-project>
  </relay-sidebar>
  <relay-page>
    <col w=fill h=fill pad="16 24" gap=18>
      <relay-said>Tidy the wire module and tell me what you changed.</relay-said>
      <relay-work label="Read 4 files, edited 1 file · 36 s"/>
      <text w=fill size=14 lh=1.55>Two helpers that did the same thing are now one.</text>
    </col>
    <col w=fill pad="0 24 16"><relay-field/></col>
  </relay-page>
  <relay-panel>
    <row w=fill h=44 pad="0 8" gap=2 items=center>
      <relay-tab icon=pen-tool label=Design fill=#242424 color=#EDEDED/>
      <relay-tab icon=git-branch label=Changes/>
      <relay-tab icon=users label=Agents/>
    </row>
  </relay-panel>
</relay-window>
```

Leave `relay-panel` out for a chat with its panel closed: the page takes the room.
