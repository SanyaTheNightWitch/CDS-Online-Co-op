#!/bin/bash
# Builds release/CDS-Online-Co-op-<version>[-debug].zip out of an already built plugin (plugin/build-clean or plugin/build).
# build_release.sh <plugin source, configured> <PivotalModKit> <built Mods folder> <unzipped dgVoodoo 2 download>
set -e
here="$(cd "$(dirname "$0")" && pwd)"; psx="$1"; kit="$2"; mods="$3"; dgv="$4"; ver="${VER:-0.3.3-test}"   # LABEL="Multi-language test": a test version, called that instead of by its number
out="$here/../release"; t="$(mktemp -d)"; name="CDS-Online-Co-op-$ver"; title="${ver/-/ }"; [ -z "$LABEL" ] || { title="$LABEL"; name="CDS-Online-Co-op-$(echo "$LABEL" | tr "A-Z " "a-z-")"; }
case "${EDITION:-clean}" in   # clean: for players. debug: the same with the test tools (the two can play together)
  clean) build="$psx/build-clean"; note="" ;; debug) build="$psx/build"; name="$name-debug"; note=" - DEBUG VERSION" ;; *) echo "EDITION is clean or debug"; exit 1 ;; esac
# each release only plays with itself: kVersion in netlobby.cpp is 10000 * major + 100 * minor + patch
IFS=. read -r a b c <<< "${ver%%-*}"; want=$((a * 10000 + b * 100 + c)); grep -q "kVersion = $want;" "$psx/src/features/netlobby.cpp" || { echo "STOP: set kVersion = $want in netlobby.cpp, build, then package"; exit 1; }
grep -q "^Version $title\." "$here/README-full.txt" || { echo "STOP: README-full.txt is not for $title"; exit 1; }
mkdir -p "$t/p/DesertStormMod" "$t/$name" "$out"
cp "$build/RelWithDebInfo/dinput8.dll" "$dgv/MS/x86/D3D8.dll" "$dgv/dgVoodoo.conf" "$t/p/"
cp -r "$mods" "$t/p/Mods"; rm -f "$t/p/Mods/DesertStormFix-report.txt"
{ cat "$here/third-party.txt"; echo "----"; echo "DesertStormFix"; echo; cat "$psx/LICENSE"; echo; echo "----"; echo "PivotalModKit"; echo; cat "$kit/LICENSE"; echo; echo "----"; echo "Lua 5.4"; echo
  sed -n '/^\* Copyright (C)/,/^\* SOFTWARE OR/p' "$psx/third_party/lua/lua.h" | sed 's/^\* \?//'; } | sed 's/\r$//; s/$/\r/' > "$t/licences.txt"
sed 's/\r$//; 2s/$/'"$note"'/; s/$/\r/' "$here/README-full.txt" > "$t/README.txt"
lang="$here/../github/readme"; if grep -qsF "${ver%%-*}" "$lang/README.de.md"; then   # the short readmes in other languages, as plain text, once they are about this version
python - "$lang" "$t/$name" <<'PY'
import re,sys
for code,n in (('de','Deutsch'),('fr','Francais'),('es','Espanol'),('it','Italiano'),('pl','Polski')):
    s=open(f'{sys.argv[1]}/README.{code}.md',encoding='utf-8').read()
    s=re.sub(r'\[README\.md\]\(README\.md\) \S+ \[INSTRUCTIONS\.md\]\(INSTRUCTIONS\.md\)','README.txt',s).replace('[CREDITS.md](CREDITS.md)','licences.txt')
    s=re.sub(r'\[([^\]]*)\]\([^)]*\)',r'\1',s).replace('**','').replace('`','')
    s=re.sub(r'(?m)^\|(?:---\|)+\n','',s); s=re.sub(r'(?m)^\| (.*?) \| (.*?) \|$',lambda m:f'  {m[1]:<18} {m[2]}',s)
    s=re.sub(r'(?<!\w)\*([^*\n]+)\*(?!\w)',r'\1',s); s=re.sub(r'(?m)^# (.*)$',lambda m:m[1]+'\n'+'='*len(m[1]),s); s=re.sub(r'(?m)^## (.*)$',lambda m:m[1].upper()+'\n'+'-'*len(m[1]),s)
    import textwrap
    out=[]
    for l in s.split('\n'):
        pre=re.match(r'(- |\d\. )?',l)[0]
        out+=[l] if len(l)<=80 or l.startswith('  ') else textwrap.wrap(l,80,subsequent_indent=' '*len(pre),break_long_words=False,break_on_hyphens=False)
    open(f'{sys.argv[2]}/README-{n}.txt','w',encoding='utf-8-sig',newline='\r\n').write('\n'.join(out))
PY
fi
if [ -n "$STEAM_API" ]; then   # Valve's steam_api.dll out of the Steamworks SDK's redistributable_bin: for Steam invites; and the files for SteamOS
  cp "$STEAM_API" "$t/p/DesertStormMod/steam_api.dll"
  mkdir "$t/$name/steamos"; cp "$here/steamos/install.py" "$t/$name/steamos/"; cp "$here/steamos/"*.desktop "$t/$name/"
fi
cp "$t/licences.txt" "$t/README.txt" "$t/p/DesertStormMod/"; cp "$t/licences.txt" "$t/README.txt" "$t/$name/"
if grep -rliaF "$(basename "$HOME")" "$t"; then echo "STOP: the files above hold this PC's user name"; exit 1; fi
python - "$t" "$name" "$out" <<'PY'
import os,sys,zipfile
t,name,out=sys.argv[1:]
def pack(src,dst,top=''):
    with zipfile.ZipFile(dst,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
        for d,_,fs in sorted(os.walk(src)):
            for f in sorted(fs): p=os.path.join(d,f); z.write(p,top+os.path.relpath(p,src).replace('\\','/'))
if sys.argv[2]!='': pack(t+'/p',t+'/payload.zip')
PY
cat > "$t/app.manifest" <<'X'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges><requestedExecutionLevel level="asInvoker" uiAccess="false"/></requestedPrivileges></security></trustInfo>
<compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application><supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/></application></compatibility>
<dependency><dependentAssembly><assemblyIdentity type="win32" name="Microsoft.Windows.Common-Controls" version="6.0.0.0" processorArchitecture="*" publicKeyToken="6595b64144ccf1df" language="*"/></dependentAssembly></dependency>
</assembly>
X
w() { cygpath -w "$1"; }
MSYS_NO_PATHCONV=1 /c/Windows/Microsoft.NET/Framework/v4.0.30319/csc.exe -nologo -optimize+ -warnaserror+ -target:winexe "-win32manifest:$(w "$t/app.manifest")" \
  "-resource:$(w "$t/payload.zip"),payload.zip" -r:System.IO.Compression.dll "-out:$(w "$t/$name/DesertStormModSetup.exe")" "$(w "$here/Setup.cs")"
python - "$(cygpath -m "$out/$name.zip")" "$(cygpath -m "$t")" "$name" <<'PY'
import os,sys,zipfile
to,t,name=sys.argv[1:]
with zipfile.ZipFile(to,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for d,_,fs in sorted(os.walk(os.path.join(t,name))):
        for f in sorted(fs):
            p=os.path.join(d,f); i=zipfile.ZipInfo.from_file(p,os.path.relpath(p,t).replace('\\','/')); i.create_system=3; i.compress_type=zipfile.ZIP_DEFLATED
            i.external_attr=(0o100755 if f.endswith(('.py','.desktop')) else 0o100644)<<16      # Linux: what may be started
            z.writestr(i,open(p,'rb').read())
PY
rm -rf "$t"; ls -la "$out"
