#!/usr/bin/env python3
"""Installer for the Conflict: Desert Storm mod on SteamOS and other Linux (Steam version of the game, run by Proton).

Takes the mod's files out of DesertStormModSetup.exe beside it. It holds no game files: DesertStorm.exe is changed in place and changed
back by --remove. Proton prefers its own dinput8.dll to the one in a game's folder, unless a launch option says otherwise. So that nobody
has to type one, the file gets a name of its own here, and the game is told that name. dgVoodoo (D3D8.dll) stays out: it is there for
Windows, its newer versions crash under Proton, and Proton has a Direct3D 8 of its own.

  python3 install.py [--remove] [--dir <game folder>] [--quiet]
"""
import hashlib, io, os, re, shutil, subprocess, sys, zipfile

APP, EXE, STATE = '211780', 'DesertStorm.exe', 'DesertStormMod'
FRESH = 'd712f5ec82c14da66b098332b3cc9c99689091f46317112ea35dfd393dc3e164'   # Steam's
READY = '5fad84215f64f9c91727ff95fcc6da1d7ba923a41fa849138e542c51617ed7a3'   # as the Windows installer leaves it
NAMES = {'dinput8.dll': 'dsfix32.dll'}
LEAVE = ('d3d8.dll', 'dgvoodoo.conf')
FLAGS = ((412, 0x40, 0x60), (415, 0xC0, 0xE0), (615, 0xC0, 0xE0), (655, 0xC0, 0xE0))
IMPORTS = ((0x291990, b'DINPUT8.DLL', b'dsfix32.dll'), (0x292588, b'D3D8.DLL', b'dsg8.dll'))   # the second: only version 2.0


class Problem(Exception):
    pass


def sha(b):
    return hashlib.sha256(b).hexdigest()


def read(p):
    with open(p, 'rb') as f:
        return f.read()


def put(path, data):
    """Written beside the target first, so that a full disk never leaves half a file."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + '.new', 'wb') as f:
        f.write(data)
    os.replace(path + '.new', path)


def plain_exe(data):
    """Steam's exe out of any of the three states; None = another exe."""
    b = bytearray(data)
    for at, old, new in FLAGS:
        if b[at:at + 1] == bytes([new]):
            b[at] = old
    for at, old, new in IMPORTS:
        if b[at:at + len(new)] == new:
            b[at:at + len(old)] = old
    return bytes(b) if sha(bytes(b)) == FRESH else None


def ready_exe(fresh):
    b = bytearray(fresh)
    for at, _, new in FLAGS:
        b[at] = new
    assert sha(bytes(b)) == READY
    at, _, new = IMPORTS[0]
    b[at:at + len(new)] = new
    return bytes(b)


def find_game():
    home = os.path.expanduser('~')
    steam = [os.path.join(home, p) for p in ('.local/share/Steam', '.steam/steam', '.steam/root', '.var/app/com.valvesoftware.Steam/.local/share/Steam',
                                             '.var/app/com.valvesoftware.Steam/data/Steam', 'snap/steam/common/.local/share/Steam')]
    libs = list(steam)
    for s in steam:
        for f in ('steamapps/libraryfolders.vdf', 'config/libraryfolders.vdf'):
            try:
                with open(os.path.join(s, f), encoding='utf-8', errors='replace') as h:
                    libs += re.findall(r'"path"\s+"([^"]+)"', h.read())
            except OSError:
                pass
    for lib in libs:
        name = 'conflict_desert_storm'
        try:
            with open(os.path.join(lib, 'steamapps', 'appmanifest_%s.acf' % APP), encoding='utf-8', errors='replace') as h:
                m = re.search(r'"installdir"\s+"([^"]+)"', h.read())
                name = m.group(1) if m else name
        except OSError:
            pass
        d = os.path.join(lib, 'steamapps', 'common', name)
        if os.path.isfile(os.path.join(d, EXE)):
            return os.path.realpath(d)
    return ''


def payload(here):
    setup = os.path.join(here, 'DesertStormModSetup.exe')
    if not os.path.isfile(setup):
        setup = os.path.join(os.path.dirname(here), 'DesertStormModSetup.exe')
    if not os.path.isfile(setup):
        raise Problem('DesertStormModSetup.exe is missing. Unpack the whole download first, then start this from the unpacked folder.')
    data = read(setup)
    end = len(data)
    while True:                                     # the zip inside: from its end record back to its start
        end = data.rfind(b'PK\x05\x06', 0, end)
        if end < 0:
            raise Problem('The download is damaged: no files in DesertStormModSetup.exe.')
        size, at = int.from_bytes(data[end + 12:end + 16], 'little'), int.from_bytes(data[end + 16:end + 20], 'little')
        start = end - size - at
        if start >= 0 and data[start:start + 4] == b'PK\x03\x04':
            break
    with zipfile.ZipFile(io.BytesIO(data[start:end + 22])) as z:
        files = {n: z.read(n) for n in z.namelist() if not n.endswith('/') and n.lower() not in LEAVE}
    return {NAMES.get(n.lower(), n): b for n, b in files.items()}


def installed(d):
    try:
        with open(os.path.join(d, STATE, 'installed.txt'), encoding='utf-8') as f:
            return [x.strip().replace('\\', '/') for x in f if x.strip()]
    except OSError:
        return []


def drop(d, name):
    p = os.path.join(d, name)
    if os.path.isfile(p):
        os.remove(p)
    p = os.path.dirname(p)
    while len(p) > len(d) and os.path.isdir(p) and not os.listdir(p):
        os.rmdir(p)
        p = os.path.dirname(p)


def give_back(d, f):
    """Our file goes, and what was there before comes back."""
    drop(d, f)
    b = os.path.join(d, STATE, 'backup', f)
    if os.path.isfile(b):
        put(os.path.join(d, f), read(b))
        drop(d, STATE + '/backup/' + f)


def check(d):
    if not d or not os.path.isfile(os.path.join(d, EXE)):
        raise Problem('The game was not found. Install Conflict: Desert Storm in Steam first, then start this again.')
    for pid in filter(str.isdigit, os.listdir('/proc') if os.path.isdir('/proc') else []):
        try:
            if read('/proc/%s/cmdline' % pid).split(b'\0')[0].replace(b'\\', b'/').endswith(b'/' + EXE.encode()):
                raise Problem('The game is running. Close it, then try again.')
        except OSError:
            pass


def install(d, here):
    check(d)
    exe = os.path.join(d, EXE)
    fresh = plain_exe(read(exe))
    if not fresh:
        raise Problem('The setup does not know this version of DesertStorm.exe, so nothing was changed.\n\n'
                      'The mod is for the Steam or GOG version and is not tested on others.\n'
                      'On Steam: right-click the game, Properties, Installed Files, Verify integrity. Then start this again.\n'
                      'On GOG: please send us the log named below, so that we can add your version.\n\n'
                      'You do not need a separate German version to play in German: with the mod you can choose German, French, Spanish,\n'
                      'Italian or Polish in the launcher\'s settings.')
    files, before = payload(here), installed(d)
    for f in files:                                 # whatever else is there under our names is put aside first
        p = os.path.join(d, f)
        if f not in before and os.path.isfile(p):
            put(os.path.join(d, STATE, 'backup', f), read(p))
    note = os.path.join(d, STATE, 'installed.txt')
    listed = lambda names: ('\r\n'.join(x.replace('/', '\\') for x in names) + '\r\n').encode()
    put(note, listed(dict.fromkeys(before + list(files))))   # before copying: --remove works even if this stops halfway
    for f in before:
        if f not in files:
            give_back(d, f)
    for f, data in files.items():
        p = os.path.join(d, f)
        put(p, data)
        if read(p) != data:
            raise Problem('This file was not written correctly: ' + f)
    put(exe, ready_exe(fresh))
    put(note, listed(files))
    return 'Updated. Your settings were kept.' if before else 'Installed. Start the game from Steam as usual, also in Gaming Mode.'


def remove(d):
    names = installed(d)
    if not names:
        raise Problem("The mod isn't installed.")
    check(d)
    exe = os.path.join(d, EXE)
    fresh = plain_exe(read(exe))
    if fresh:
        put(exe, fresh)
    for f in names:
        give_back(d, f)
    for f in ('DesertStormFix.log', 'Mods/DesertStormFix-report.txt', STATE + '/compat.txt', STATE + '/installed.txt'):
        drop(d, f)
    return 'Removed. The game is back to how it was. Your saved games were not touched.'


def tell(text, bad, quiet):
    print(text)
    if quiet:
        return
    title = 'Conflict: Desert Storm mod'
    for cmd in (['kdialog', '--title', title, '--error' if bad else '--msgbox', text],
                ['zenity', '--error' if bad else '--info', '--no-markup', '--title=' + title, '--text=' + text]):
        if shutil.which(cmd[0]):
            subprocess.run(cmd, stderr=subprocess.DEVNULL)
            return


LOG = 'CDS-setup-log.txt'


def report(d, here, removing, reason):
    """What a failed attempt leaves for a bug report, without the user's name; returns where it is."""
    out = ['CDS Online Co-op setup log (Steam Deck / Linux)', 'Tried to: %s the mod' % ('remove' if removing else 'install'), '', 'REASON', reason, '']
    try:
        with open('/etc/os-release', encoding='utf-8') as f:
            out += ['System: ' + ''.join(x[12:].strip() for x in f if x.startswith('PRETTY_NAME=')).strip('"')]
        out += ['Kernel: ' + os.uname().release, 'Language: ' + os.environ.get('LANG', '?')]
    except (OSError, AttributeError):
        pass
    out += ['Python: ' + sys.version.split()[0], 'Folder: ' + (d or 'not found')]
    try:
        b = read(os.path.join(d, EXE))
        out += ['%s: %s, %d bytes, SHA-256 %s%s' % (EXE, "Steam's" if plain_exe(b) else 'UNKNOWN', len(b), sha(b), ', CD version with SafeDisc' if b'BoG_ *90.0&!!' in b else '')]
        out += ['Mod installed there: ' + ('yes' if installed(d) else 'no'), 'Free space: %d MB' % (shutil.disk_usage(d).free >> 20), '']
        out += ['%10d  %s' % (os.path.getsize(os.path.join(d, f)), f) for f in sorted(os.listdir(d)) if not f.lower().endswith('.sav')]
    except (OSError, TypeError) as x:
        out += ['? (%s)' % x]
    text, home = '\n'.join(out) + '\n', os.path.expanduser('~')
    for name in {os.path.basename(home), os.environ.get('USER', '')} - {'', 'deck', 'root'}:
        text = re.sub(r'(?<!\w)' + re.escape(name) + r'(?!\w)', '<name>', text)
    for to in (os.path.dirname(here), home):
        try:
            with open(os.path.join(to, LOG), 'w', encoding='utf-8') as f:
                f.write(text)
            return os.path.join(to, LOG)
        except OSError:
            pass
    return ''


def main(a):
    here = os.path.dirname(os.path.abspath(__file__))
    quiet, d = '--quiet' in a, ''
    try:
        d = os.path.abspath(a[a.index('--dir') + 1]) if '--dir' in a else find_game()
        text, bad = remove(d) if '--remove' in a else install(d, here), False
    except (Problem, OSError, ValueError, zipfile.BadZipFile) as x:
        text, bad = str(x) if isinstance(x, Problem) else "It didn't work: %s" % x, True
        log = report(d, here, '--remove' in a, text)
        if log:
            text += '\n\nTo report this, send the file %s. It says what went wrong and is here:\n%s' % (LOG, log)
    tell(text, bad, quiet)
    return int(bad)


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
