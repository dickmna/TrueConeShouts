"""Build the player FOMOD from compiled game files. Source stays on GitHub."""
import argparse,hashlib,pathlib,subprocess,zipfile,xml.etree.ElementTree as ET

repo=pathlib.Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--data',type=pathlib.Path,required=True,help='Installed Data directory containing the DLL and INI')
p.add_argument('--soul-tear',type=pathlib.Path,required=True,help='Verified SoulTearCone.esp')
p.add_argument('--output',type=pathlib.Path,required=True)
a=p.parse_args()
files={}
for n in ('ModuleConfig.xml','info.xml'):
    files['fomod/'+n]=(repo/'installer/fomod'/n).read_bytes()
    assert b'encoding="UTF-8"' in files['fomod/'+n].split(b'\n',1)[0], 'Use a double-quoted XML encoding declaration for the native installer'
for n in ('ConeShoutRuntimeVisuals.dll','ConeShoutRuntimeVisuals.ini'):
    files['core/Data/SKSE/Plugins/'+n]=(a.data/'SKSE/Plugins'/n).read_bytes()
for n in ('README.md','CHANGELOG.md','THIRD_PARTY.md','LICENSE','BUILD_INFO.md'):
    files['core/'+n]=(repo/n).read_bytes()
for n in (repo/'licenses').iterdir():
    if n.is_file():files['core/licenses/'+n.name]=n.read_bytes()
sha=subprocess.check_output(['git','rev-parse','HEAD'],cwd=repo,text=True).strip()
files['core/SOURCE.txt']=('Complete corresponding source and build instructions:\nhttps://github.com/dickmna/TrueConeShouts/tree/'+sha+'\n').encode()
files['optional/SoulTearCone/SoulTearCone.esp']=a.soul_tear.read_bytes()
files['optional/SoulTearCone/Docs/SoulTearCone/README.md']=(repo/'installer/SoulTearCone-README.md').read_bytes()
for e in ET.fromstring(files['fomod/ModuleConfig.xml']).iter():
    if e.tag not in ('file','folder'):continue
    s=e.get('source','').replace('\\','/').rstrip('/')
    assert s in files or any(n.startswith(s+'/') for n in files),f'Missing FOMOD source: {s}'
assert all(pathlib.PurePosixPath(n).suffix.lower() not in ('.cpp','.h','.hpp','.cs','.psc','.pdb','.zip','.7z') for n in files)
a.output.parent.mkdir(parents=True,exist_ok=True)
with zipfile.ZipFile(a.output,'w',compression=zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for n,b in files.items():
        zi=zipfile.ZipInfo(n,date_time=(2026,10,5,0,0,0));zi.compress_type=zipfile.ZIP_DEFLATED;z.writestr(zi,b)
print({'archive':a.output.name,'bytes':a.output.stat().st_size,'sha256':hashlib.sha256(a.output.read_bytes()).hexdigest(),'source_commit':sha})
