# Credits and licences

## Contributors to this mod
- [SanyaTheNightWitch](https://github.com/SanyaTheNightWitch): idea, direction and play testing
- [Claude](https://claude.com/claude-code), Anthropic's AI: code, automatic tests and documentation

### Made with AI
All of this mod's own code, tests and texts were written by AI: Claude, by Anthropic, directed and play tested by the owner of this
repository. The projects it is built on (DesertStormFix, PivotalModKit, Lua) and the artwork are their authors' own work and are not
covered by this statement.

## Work by others

| Work | By | Licence | In this repository | In the download | Changed |
|---|---|---|---|---|---|
| [DesertStormFix / PivotalFix-ScriptExtender](https://github.com/eSKylezZ/PivotalFix-ScriptExtender) | eSKylezZ | MIT | Yes, `plugin/` | Yes | Yes: online co-op, tanks, sandbox and more added |
| [PivotalModKit](https://github.com/eSKylezZ/PivotalModKit) | eSKylezZ | MIT | No, needed to rebuild `Mods/` | Mods made with it | No |
| [Lua 5.4](https://www.lua.org) | Lua.org, PUC-Rio | MIT | Yes, `plugin/third_party/lua` | Yes | No |
| [PS5 and Xbox Series Button Icons and Controls](https://zacksly.itch.io) | Zacksly | [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) | Yes, `plugin/src/generated/controller_*.png` | Yes | Yes: cropped to the controller and scaled |
| [Input Prompts](https://www.kenney.nl) | Kenney | CC0 | Yes, `plugin/assets/input-prompts` | Yes | Yes: scaled; Xbox icons redrawn darker |
| [dgVoodoo 2](http://dege.fw.hu/dgVoodoo2/) | Dege | Its own terms, which allow game mods to include unmodified parts | **No** | Yes, `D3D8.dll` | No |
| [Steamworks SDK](https://partner.steamgames.com): `steam_api.dll` | Valve | Steamworks SDK Access Agreement | **No** | Yes | No |

`installer/third-party.txt` and the licence texts of the above are in every download as `licences.txt`.

## Not here, please keep it that way
- Anything from the game: programs, levels, models, textures, sounds. The files in `Mods/` only name the game's files and say what
  to change; the mod builds the rest from the player's own copy. (`docs/lobby.jpg` is a
  screenshot of the game with the mod; what it shows of the game belongs to the game's owners.)
- `steam_api.dll` and the Steamworks SDK. If you build a release with Steam invites, you get the SDK from Valve yourself and accept
  Valve's agreement.
- dgVoodoo's files. Get them from Dege's site.

Conflict: Desert Storm and its names belong to their owners. This is an unofficial fan mod, not affiliated with or endorsed by them,
by Valve, or by anyone in the table.
