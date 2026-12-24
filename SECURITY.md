# Security policy

## Which versions get fixes
Only the newest version on the [releases page](../../releases). Please update before you report something.

## What counts
The mod runs inside the game and, in online co-op, exchanges data with another PC. Examples of security problems:
- Something another player sends can crash the game on purpose, run code, or read or change files
- The installer or the uninstaller changes files outside the game's folder and its own settings
- The mod sends something to somebody it shouldn't

A mission that hangs, a co-op game that drifts apart, or an ordinary crash is a bug: use the bug report form for those.

## How to report
**Please don't put the details in a public issue.** Open the **Security** tab of this repository and choose **Report a vulnerability**; only
you and the maintainer can see that. If there is no such button, open an issue that only says you found a security problem, without
details, and the maintainer will arrange a private way.

Helpful to include: the version, what happens, and the steps to make it happen. Don't attach files of the game.

This is a hobby project by volunteers, so there is no fixed time for an answer and no reward. Real problems come before everything
else. Please give us a fair chance to release a fix before you publish the details. You will be named in the change log if you like.

## Good to know
- Get the mod only from this repository's releases page
- The programs are not signed, so Windows may warn about them. All of the source is here, and [BUILD.md](BUILD.md) says how to build it yourself
- For co-op by address, play with people you trust: a direct connection shows each player the other's network address
