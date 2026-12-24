"""Looks at the files of a pull request and turns the check red for game files, programs and anything else that doesn't belong here.

It only reads the files as data through GitHub's API; nothing from a pull request is ever run. It finds the obvious cases, not everything:
every pull request still needs a person to look at it.

  check_files.py            the pull request in PR_NUMBER of REPO (needs gh and GH_TOKEN)
  check_files.py --test     its own test, and all files of this repository
"""
import json, os, subprocess, sys

TEXT = {'.c', '.cc', '.cpp', '.cs', '.def', '.h', '.hpp', '.in', '.rc', '.cmake', '.py', '.sh', '.lua', '.json', '.md', '.txt', '.yml', '.yaml',
        '.desktop', '.weapon', '.uses', '.envpatch', '.rmdpatch', '.binpatch'}
NAMES = {'license', '.gitignore', '.gitattributes'}
PICTURES = {'.png': (b'\x89PNG',), '.jpg': (b'\xff\xd8\xff',), '.jpeg': (b'\xff\xd8\xff',), '.ico': (b'\0\0\1\0',)}
PROGRAMS = {'.exe', '.dll', '.pdb', '.lib', '.obj', '.sys', '.scr', '.msi', '.com', '.so', '.jar'}
SCRIPTS = {'.bat', '.cmd', '.ps1', '.vbs', '.js', '.lnk', '.reg', '.hta'}
PACKED = {'.zip', '.7z', '.rar', '.gz', '.tar', '.iso', '.cab'}
GAME = {'.dat', '.sch', '.psf', '.key', '.sav', '.dds', '.tga', '.bmp', '.wav', '.mp3', '.ogg', '.bik', '.avi', '.mpg', '.mp4', '.rmd', '.env', '.csv'}
MAX_TEXT, MAX_PICTURE, MAX_LINE = 1_000_000, 400_000, 5_000
KEEP = {'plugin/src/generated/game_icons.bin'}   # made by scripts/gen_game_icons.py from free icons; a changed one still has to be looked at


def check(path, data):
    """(problem or None, note or None)"""
    name = path.rsplit('/', 1)[-1].lower()
    ext = '.' + name.rsplit('.', 1)[1] if '.' in name else ''
    if data is None:
        return "couldn't be read, so it has to be looked at by hand", None
    if data[:2] == b'MZ' or data[:4] == b'\x7fELF' or ext in PROGRAMS:
        return 'is a program or part of one', None
    if ext in SCRIPTS:
        return 'is a kind of script this project does not use', None
    if ext in PACKED or data[:4] in (b'PK\3\4', b'Rar!', b'7z\xbc\xaf'):
        return 'is a packed archive', None
    if ext in GAME:
        return 'has the type of a game file, sound, video or texture', None
    if ext in PICTURES:
        if not data.startswith(PICTURES[ext]):
            return "is named like a picture but isn't one", None
        if len(data) > MAX_PICTURE:
            return 'is a large picture (over 400 KB)', None
        return None, 'is a picture: check where it comes from'
    if ext not in TEXT and name not in NAMES:
        return 'is a type of file this project does not use', None
    if data.count(0) > 8:   # (mods.cpp has a few in a string)
        return 'is named like a text file but holds something else', None
    if len(data) > MAX_TEXT:
        return 'is a very large text file (over 1 MB)', None
    if max(map(len, data.split(b'\n'))) > MAX_LINE:
        return 'has an extremely long line, which can hide code or a packed file', None
    if path.lower().startswith('.github/'):
        return None, 'changes how this page or its checks work'
    return None, None


def clean(s):   # names come from strangers: nothing in them may be taken for a command or formatting
    return ''.join(c if c.isprintable() and c not in '`<>|' else '?' for c in s)[:200]


def report(files):
    bad, notes = [], []
    for path, data in files:
        problem, note = check(path, data)
        if problem: bad.append(f'- {clean(path)}: {problem}')
        if note: notes.append(f'- {clean(path)}: {note}')
    lines = [f'{len(files)} added or changed files looked at.']
    if bad: lines += ['', 'These need a closer look before this can go in:'] + bad + ['', 'What is okay and what is not: CONTRIBUTING.md']
    else: lines += ['', 'No game files or programs found. A person still has to review the change.']
    if notes: lines += ['', 'To look at:'] + notes
    text = '\n'.join(lines)
    print(text)
    if os.environ.get('GITHUB_STEP_SUMMARY'):
        with open(os.environ['GITHUB_STEP_SUMMARY'], 'a', encoding='utf-8') as f: f.write(text + '\n')
    return not bad


def gh(*args):
    r = subprocess.run(['gh', 'api', *args], capture_output=True)
    return r.stdout if r.returncode == 0 else None


def pull_request(repo, number):
    info = gh(f'repos/{repo}/pulls/{number}')
    if info is None: sys.exit("The pull request couldn't be read.")
    count, found, page = json.loads(info)['changed_files'], [], 1
    while True:
        part = gh(f'repos/{repo}/pulls/{number}/files?per_page=100&page={page}')
        if part is None: sys.exit("The list of files couldn't be read.")
        part = json.loads(part)
        found += part
        if len(part) < 100: break
        page += 1
    if len(found) < count: sys.exit(f'Only {len(found)} of {count} files are listed: too many to check. Please split it up.')
    raw = 'Accept: application/vnd.github.raw+json'
    return [(f['filename'], gh('-H', raw, f'repos/{repo}/git/blobs/{f["sha"]}') if f.get('sha') else None) for f in found if f['status'] != 'removed']


def test():
    png = b'\x89PNG\r\n' + b'\0' * 50
    wrong = [('a/DesertStorm.exe', b'MZ'), ('x.lua', b'MZ\x90\0'), ('steam_api.DLL', b'x'), ('Levels/m1.DAT', b'x'), ('s.wav', b'RIFF'), ('mods.zip', b'PK\3\4'),
             ('readme.txt', b'PK\3\4zz'), ('a.lua', b'a\0b' * 9), ('big.png', png + b'x' * 500_000), ('fake.png', b'DDS |'), ('fix.ps1', b'x'), ('noend', b'x'),
             ('a.cpp', b'x' * 6000), ('gone.md', None), ('tex.dds', b'DDS '), ('new.bin', b'x'), ('huge.txt', b'x\n' * 600_000)]
    right = [('Mods/a/b.lua', b'print(1)\n'), ('plugin/icon.PNG', png), ('LICENSE', b'MIT'), ('docs/x.md', b'hello'), ('.github/workflows/a.yml', b'on: push\n')]
    for p, d in wrong: assert check(p, d)[0], p
    for p, d in right: assert not check(p, d)[0], p
    assert check('plugin/icon.png', png)[1] and check('.github/a.yml', b'x')[1]
    assert '\n' not in clean('a\n::error::x') and '`' not in clean('`x`')
    names = subprocess.run(['git', 'ls-files', '-z'], capture_output=True, check=True).stdout.decode().split('\0')
    odd = [(n, check(n, open(n, 'rb').read())[0]) for n in names if n and n not in KEEP]
    odd = [o for o in odd if o[1]]
    for n, why in odd: print(f'- {n}: {why}')
    print(f'{len(wrong) + len(right)} cases and {len(names) - 1} files of this repository: ' + ('PROBLEM' if odd else 'as expected'))
    return not odd


if __name__ == '__main__':
    ok = test() if '--test' in sys.argv else report(pull_request(os.environ['REPO'], int(os.environ['PR_NUMBER'])))
    sys.exit(0 if ok else 1)
