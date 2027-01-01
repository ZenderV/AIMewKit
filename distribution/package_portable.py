"""Create the Windows player archive with a verified loader and only the sidebar delta."""
from pathlib import Path
import base64, hashlib, json, os, subprocess, zipfile

import sys
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from distribution.dependencies import loader
from distribution.compat.build_27561992 import GAME_HASH
from distribution.compat.sidebar import BASE, NEW

base=Path(__file__).resolve().parent
root=base.parent
from distribution.dev_game import GAME as game
from distribution.versions import RELEASE as version
build=root/'build/beta-27561992'/('player-'+version)
name='AIMewKit-v'+version
archive=Path(os.environ.get('AIMEWKIT_ARCHIVE',root/'releases'/(name+'.zip')))
installer_src=base/'installer'
exe=GAME_HASH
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
    changes=json.loads((build/'sidebar.json').read_text('ascii'))
    files={room+'RoomCatList.dll':(build/'RoomCatList.dll').read_bytes(),
           pantry:(build/'MewKitPantry.dll').read_bytes(),
           room+'modinfo.gon':b'requires_version 1.2\n'}
    for license in ['Dear-ImGui.txt','MewUI-API.txt','Mewjector.txt']:
        files[room+'licenses/'+license]=(root/'licenses'/license).read_bytes()
    files[room+'licenses/RoomCatList.txt']=(root/'licenses/RoomCatList.txt').read_bytes()
    files[room+'licenses/AIMewKit.txt']=(root/'LICENSE').read_bytes()
    files[sidebar]=None
    files['chainloader.ini']=(
        b'[Chainloader]\r\nScanPath=mods\r\nScanGameDir=0\r\nEnabled=1\r\nLogging=0\r\n'
        b'[LoadOrder]\r\nMod1=RoomCatList\\RoomCatList.dll\r\n\r\nMod2=MewKitPantry\\MewKitPantry.dll\r\n')
    from tools.check_cpu import verify
    # Always scan the actual buffers that go into the ZIP, including --offline
    # packaging and direct invocations with previously compiled DLLs.
    for key, data in files.items():
        if key.endswith(".dll"):
            verify(key,data)
    notices=(build/'HiGHS-notices.txt').read_bytes()
    if b'Copyright (c) 2024 HiGHS' not in notices:
        raise ValueError('Missing HiGHS attribution')
    files[room+'licenses/HiGHS-notices.txt']=notices
    files['version.dll']=loader(offline=True)
    code=(installer_src/'PlayerInstall.cs').read_text('utf8')
    def strings(items):return ',\n'.join('@"'+x+'"' for x in items)
    args={'VERSION':version,'BASE':BASE,'SIDE':NEW,'GAME':exe,'FILES':strings(k.replace('/','\\') for k in files),
          'EXPECTED':strings(sha(v) if v else NEW for v in files.values()),
          'CHANGES':strings(f'{i},{sz},'+base64.b64encode(bytes.fromhex(data)).decode() for i,sz,data in changes)}
    args['OLD_PANTRY']=strings(['10cf7bbd589d17f22c042715714866fc8726df8e2b64b9af9002b11c5a3e85f9',
                                '81bfb000c42a3defeea264370219cdf69ecf63e601406226dea07abff9d4062f'])
    args['PREVIOUS']=strings(['82434092b14b8d00ae84208a8770377b3d487a5f552ad22ad9b0e836998dff0f',
                              'e4965b1f014c27e0ca5db1f82101f9e6a54ecfe6c24d6e65e499c4629edeff2e',
                              '27404921c2059ff37643c207656b76fa0d422556f9170ef59ff4f3953fcd00cf',
                              'a0a838ea5b6d03007d48f2b748c290e444fd351b65b841b29afc9c1ecb904267',
                              '39862a2ea2fb630a5e7bb4cc71bb4f5efa878ff69bfd73b6140414bff9d3086a',
                              'd0dbac4d4f0fa1ed35861ebe3469f793555e460aeaadd9f8e6f24b2475df09b8',
                              '638a586cabbde211c39b3bbddd34881dffc0deaab70ce1dc4a555ac57fa6bcb7',
                              'cd282225c7212444a6c7a44f13cbc69eb9bd78d6cfc25e2de9d8dc1381d0bd00',
                              '540c377893c09e9e257c1424da8be3889e7f71b33fa7b4c0b37faef055da1102',
                              '870d5ddc2e607685101ae384524f82bac76556354100aba139ef604dffb9b06e'])
    for key,v in args.items():code=code.replace('@'+key+'@',v)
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
    archive.parent.mkdir(exist_ok=True,parents=True)
    payload={'安装说明.txt':doc(installer_src/'安装说明.txt'),installer.name:installer.read_bytes(),
             uninstaller.name:uninstaller.read_bytes(),'玩家说明.txt':doc(root/'docs/PLAYER.md')}
    payload.update({'files/'+k:v for k,v in files.items() if v})
    # The hand installation path uses the very same delta, never a complete game SWF.
    patch = dict(game=exe, base=BASE, expected=NEW, changes=[
        dict(start=i, remove=sz, add=base64.b64encode(bytes.fromhex(data)).decode())
        for i,sz,data in changes
    ])
    payload['手动安装指南.txt']=doc(installer_src/'手动安装指南.txt')
    page=doc(installer_src/'生成侧栏.html')
    assert page.count(b'@PATCH@')==1
    payload['手动安装/生成侧栏.html']=page.replace(b'@PATCH@',json.dumps(patch).encode('ascii'))
    payload['手动安装/文件清单.sha256']=''.join(
        f'{sha(data) if data is not None else NEW}  {path}\r\n'
        for path,data in sorted(files.items())
    ).encode('ascii')
    with zipfile.ZipFile(archive,'x',zipfile.ZIP_DEFLATED) as z:
        for k,v in payload.items():z.writestr(name+'/'+k,v)
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None and len(z.namelist())==len(payload)
    checksum=sha(archive.read_bytes())
    print(archive,archive.stat().st_size,checksum)
    archive.with_suffix(".zip.sha256").write_text(checksum+"  "+archive.name+"\n",encoding="utf8")

if __name__=='__main__':assemble()
