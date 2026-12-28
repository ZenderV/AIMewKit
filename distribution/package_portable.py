"""Create the Windows player archive with a verified loader and only the sidebar delta."""
from pathlib import Path
import base64, hashlib, os, subprocess, zipfile

import sys
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from distribution.ui.prepare_sidebar import original
from distribution.compat.sidebar_27557204 import BASE, NEW, delta

base=Path(__file__).resolve().parent
root=base.parent
from distribution.dev_game import GAME as game
version='0.1.11'
build=root/'build/beta-27561992'/('player-'+version)
name='MewKit-v'+version
archive=root/'releases'/(name+'.zip')
installer_src=base/'installer'
exe='75fd129bd50cb7fc056530032f8846166795baed48b3a0a745fc3e1ddb230428'
pantry='mods/MewKitPantry/MewKitPantry.dll'
room='mods/RoomCatList/'
sidebar=room+'swfs/house.swf'
sha=lambda data:hashlib.sha256(data).hexdigest()

def verified(file, expected):
    data=(game/file).read_bytes()
    if sha(data)!=expected:raise RuntimeError(file)
    return data

def assemble():
    verified('Mewgenics.exe',exe)
    changes=delta(original(game),verified(sidebar,NEW))
    files={room+'RoomCatList.dll':(build/'RoomCatList.dll').read_bytes(),
           pantry:verified(pantry,'10cf7bbd589d17f22c042715714866fc8726df8e2b64b9af9002b11c5a3e85f9'),
           room+'modinfo.gon':b'requires_version 1.2\n'}
    for license in ['Dear-ImGui.txt','MewUI-API.txt','Mewjector.txt']:
        files[room+'licenses/'+license]=(root/'licenses'/license).read_bytes()
    files[room+'licenses/RoomCatList.txt']=(root/'licenses/RoomCatList.txt').read_bytes()
    files[room+'licenses/AIMewKit.txt']=(root/'LICENSE').read_bytes()
    files[sidebar]=None
    files['chainloader.ini']=verified('chainloader.ini','4a189ddb7a94adca19fc3010509dd4b91f3005c9e034b2604af6b908c2e66266').replace(b'Logging=1',b'Logging=0')
    files['version.dll']=verified('version.dll','545694a143fb2e082ad7f17ad848e26e3d62165ee79e3f83ee183ea88909c1e5')
    code=(installer_src/'PlayerInstall.cs').read_text('utf8')
    def strings(items):return ',\n'.join('@"'+x+'"' for x in items)
    args={'BASE':BASE,'SIDE':NEW,'GAME':exe,'FILES':strings(k.replace('/','\\') for k in files),
          'EXPECTED':strings(sha(v) if v else NEW for v in files.values()),
          'CHANGES':strings(f'{i},{sz},'+base64.b64encode(bytes.fromhex(data)).decode() for i,sz,data in changes)}
    for key,v in args.items():code=code.replace('@'+key+'@',v)
    args['PREVIOUS']=strings(['39862a2ea2fb630a5e7bb4cc71bb4f5efa878ff69bfd73b6140414bff9d3086a',
                              'd0dbac4d4f0fa1ed35861ebe3469f793555e460aeaadd9f8e6f24b2475df09b8',
                              '638a586cabbde211c39b3bbddd34881dffc0deaab70ce1dc4a555ac57fa6bcb7',
                              'cd282225c7212444a6c7a44f13cbc69eb9bd78d6cfc25e2de9d8dc1381d0bd00',
                              '540c377893c09e9e257c1424da8be3889e7f71b33fa7b4c0b37faef055da1102',
                              '870d5ddc2e607685101ae384524f82bac76556354100aba139ef604dffb9b06e'])
    removal=(installer_src/'PlayerUninstall.cs').read_text('utf8')
    for key,v in args.items():removal=removal.replace('@'+key+'@',v)
    uninstaller=build/'卸载养猫助手.exe'
    installer=build/'安装养猫助手.exe'
    compiler=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    for stem,text,program in [('PlayerInstall',code,installer),('PlayerUninstall',removal,uninstaller)]:
        script=build/(stem+'.cs')
        script.write_text(text,'utf-8-sig')
        subprocess.run([compiler,'/nologo','/target:winexe','/platform:x64','/optimize+','/r:System.Windows.Forms.dll',
                        '/out:'+program.name,script.name],cwd=build,check=True)
    doc=lambda path:path.read_text('utf8').replace('\n','\r\n').encode('utf-8-sig')
    archive.parent.mkdir(exist_ok=True)
    payload={'安装说明.txt':doc(installer_src/'安装说明.txt'),installer.name:installer.read_bytes(),
             uninstaller.name:uninstaller.read_bytes(),'玩家说明.txt':doc(root/'docs/PLAYER.md')}
    payload.update({'files/'+k:v for k,v in files.items() if v})
    with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED) as z:
        for k,v in payload.items():z.writestr(name+'/'+k,v)
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None and len(z.namelist())==len(payload)
    print(archive,archive.stat().st_size,sha(archive.read_bytes()))

if __name__=='__main__':assemble()
