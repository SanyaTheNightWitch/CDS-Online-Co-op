# Contributing

Thanks for wanting to help! Bug reports, fixes and ideas are all welcome.

## Please don't add game files
Conflict: Desert Storm belongs to its owners, so nothing copied from the game can go in this repository. That covers pull requests, and
also files attached to issues and comments.

**Not okay**
- The game's programs (`.exe`, `.dll`), levels, archives, models, textures, sounds, music, voices or videos, whole or in part
- Game files that were extracted, converted, edited or upscaled
- Copyrighted material from other games, films, music or websites, unless its licence allows it
- Valve's `steam_api.dll` or Steamworks SDK files, and dgVoodoo's files

**Okay**
- Your own code, scripts, texts and artwork
- Changes to the files in `Mods/` that only name the game's files and say what to change
- A small interface touch-up, such as one cleaned-up or upscaled icon. Say in the pull request where it came from
- Work by others under a licence that allows it. Name the author and the licence, and add them to [CREDITS.md](CREDITS.md)
- Screenshots that show a bug

Not sure about something? Ask in an issue first, without attaching the file.

## Other rules for pull requests
- No compiled programs, and no scrambled or hidden code. Everything has to be readable, so it can be reviewed.
- Say what you changed, why, and how you tested it. For co-op changes, both players need the same build.
- Keep it to one thing per pull request if you can.
- By sending it, you agree that your part is under this project's [MIT licence](LICENSE).

An automatic check looks for game files and programs in every pull request. If it turns red by mistake, just say so. Every change is also
reviewed by a person before it goes in. Pull requests with game files will be closed, even if the rest is good, and you're welcome to
send them again without those files.

How to build the mod: [BUILD.md](BUILD.md). Please also read the [code of conduct](CODE_OF_CONDUCT.md), and report security problems as
[SECURITY.md](SECURITY.md) says, not in a public issue.
