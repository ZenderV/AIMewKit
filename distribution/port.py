"""Build the player plugin or an opt-in development variant."""

import sys
from pathlib import Path
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import hashlib
import json
import os
import re
import subprocess
from concurrent.futures import ThreadPoolExecutor
from tempfile import TemporaryDirectory

from distribution.audit import Game
from distribution.versions import DEVELOPMENT, PREVIEW, RELEASE
from distribution.compat.build_27561992 import BUILD as build, BINDINGS, SITES
from distribution.dependencies import prepare
from distribution.dev_game import GAME
from rooms.compile import compile_imgui
from sim.home.core.catalog import ROOT as root
from tools.build import WINDOWS_X64, compiler_env

out=root/f'build/beta-{build}'
live='--shared-preview' not in sys.argv
version=PREVIEW if not live else DEVELOPMENT if '--shared-player' in sys.argv else RELEASE
package=out/('player-'+version)
work=package/'overlay'
objects=package/'obj'
site=SITES.__getitem__


def overlay(new,table):
    work.mkdir(parents=True,exist_ok=True)
    objects.mkdir(exist_ok=True)
    from rooms.source_tree import headers
    import rooms.integrate  # emit the pinned translation units in the fresh host
    def addr(m):
        n=int(m[0],16)
        if path.name=='player_furniture_native.inl' and n in furniture_rvas:return m[0]
        if n in table:return hex(table[n])
        if 0x10000<n<0x1450000 and n not in (0x100000,0xfffff):
            raise ValueError('Unreviewed address '+m[0])
        return m[0]
    def guard(m):
        r=int(m[1],16)
        before=bytes.fromhex(m[2].replace('\\x',''))
        return m[0].replace(m[2],''.join('\\x%02x'%x for x in new.read(table[r],len(before))))
    def native(m):
        r=int(m[1],16)
        return m[0].replace(m[2],', '.join('0x%02X'%x for x in new.read(table[r],16)))
    src=host/'src'
    files=[*src.iterdir(),*(host/'build').glob('*.inl'),*(host/'build').glob('*.hpp'),
           *headers(),
           *(sdk/'src/native').glob('mew_ui_api.*'),root/'pantry/pantry.c',
           *(host/'build'/name for name in ('mk_details.cpp','mk_sidebar.cpp','mk_actions.cpp','mod.cpp'))]
    for path in files:
        if not path.is_file() or path.suffix not in ('.cpp','.inl','.hpp','.h','.c') or path.name.startswith(('test','instrumented')):continue
        body=path.read_text(encoding='utf8')
        if (path.name!='mod.cpp' or path.parent==host/'build'):
            from distribution.ui.player_overlay import customize
            body=customize(path.name,body)
        if path.name=='night_native.inl':
            # Extra guards for the previously validated office layout.
            assert new.read(site(0x28f926),3)==bytes.fromhex('48 8d 15')
            assert new.read(site(0x28f94b),7)==bytes.fromhex('49 89 86 90 00 00 00')
            # Owner -> controller -> NPC, current sequence piece and native
            # input pulse. Never infer the same layout on a new game build.
            for address,code in {
                0x28f8bb:'49894648418b4e388988f0000000',
                0x90ee92:'c6476001eb1548b9000000000000f03f49898890000000c6476000',
                0x912546:'41807e60007525',0x912660:'41807e60007525',
                0x912658:'41c686f80000000141807e6000',
                0x912c40:'488b91c800000048',0x912c92:'4969d0b000000048',
            }.items():
                expected=bytes.fromhex(code)
                if new.read(site(address),len(expected))!=expected:raise ValueError('NPC dialogue layout changed')
            body='#define MK_VERIFIED_OFFICE_EXIT 1\n'+body
        if path.name=='native_signatures.generated.hpp':
            body,count=re.subn(r'\{(0x[\da-fA-F]+), \{([^}]+)\}',native,body)
            assert count>=80
        if path.name in ('game_reader.cpp','pantry.c','clean_native.inl'):
            body,count=re.subn(r'(0x[\da-fA-F]+)[^"\n]{0,8}"((?:\\x[\da-fA-F]{2})+)"',guard,body)
            assert count=={'game_reader.cpp':6,'pantry.c':4,'clean_native.inl':5}[path.name],(path,count)
        if path.name in ('clean_native.inl','decor.hpp'):
            assert 'p+0x2d8' in body
            body=body.replace('p+0x2d8','p+0x318')
        if path.name in ('clean_native.inl','pantry.c'):
            assert 'table+0x4460' in body
            body=body.replace('table+0x4460','table+0x4480')
        if path.name=='decor.hpp':
            assert 'table+0x3f00' in body
            body=body.replace('table+0x3f00','table+0x3f20').replace('table+0x3ea0','table+0x3ec0')
        if path.name=='player_furniture_native.inl':
            furniture_rvas={0x2fd730:'4055574883ec28488b79',0x2fd590:'48895c241048896c2418',
                    0x1b2fa0:'48895c241048896c2418',0x98aa70:'40574883ec2080b9b004',
                    0x2fd1c0:'405357415541574883ec',0x96e060:'40564883ec20488b7118',
                    0x1ac420:'40574883ec4080795800',0x349650:'b8ec030000c3'}
            for rva,code in furniture_rvas.items():
                assert new.read(rva,len(code)//2)==bytes.fromhex(code),hex(rva)
        stamp,size=1797825745,22749184
        body=body.replace('25143593',str(build)).replace('1788629477u',f'{stamp}u').replace('22495232u',f'{size}u')
        lines=[]
        for line in body.splitlines(keepends=True):
            code,sep,comment=line.partition('//')
            lines.append(re.sub(r'0x[\da-fA-F]+',addr,code)+sep+comment)
        dest=work/path.name
        content=''.join(lines).encode('utf8')
        if not dest.exists() or dest.read_bytes()!=content:dest.write_bytes(content)
    (work/'player_version.hpp').write_text(f'#pragma once\n#define MK_PLAYER_VERSION "{version}"\n', 'ascii')
    if live:
        from rooms.generators.player_pf import generate
        generate(work)
        for name in ("pf_input.hpp", "pf_model.hpp", "pf_grid.hpp", "pf_pack.hpp"):
            (work/name).write_bytes((root/"rooms/furniture"/name).read_bytes())
    (package/'addresses.json').write_text(json.dumps({hex(k):hex(v) for k,v in sorted(table.items())},indent=2))

def compile_beta():
    def run(args,log):
        with (objects/log).open('wb') as f:
            p=subprocess.run([zig,args[0],*WINDOWS_X64,*args[1:]],cwd=host,stdout=f,stderr=f)
        if p.returncode:raise RuntimeError((objects/log).read_text(encoding='utf8',errors='replace')[-1800:])
    def compile_one(name):
        c=name in ['mew_ui_api','pantry']
        dest=objects/(name+'.obj')
        src=work/(name+('.c' if c else '.cpp'))
        cmd=['cc'] if c else ['c++','-std=c++17']
        if not c:cmd.extend(['-DMK_BETA_PURE','-DMK_PLAYER'])
        if not c:cmd.extend(['-DMK_PX_SHARED','-DMK_PX_PREVIEW'])
        if live and not c:cmd.extend(['-DMK_PX_LIVE','-DMK_PF_LIVE'])
        run([*cmd,'-O1','-fms-extensions','-fno-sanitize=all','-DNDEBUG','-D_CRT_SECURE_NO_WARNINGS',
             '-DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD','-DIMGUI_USE_WCHAR32','-I'+str(work),'-Ivendor/imgui',
             '-Ivendor/mew-ui-api/src/native','-c',src,'-o',dest],name+'.log')
        print(name,flush=True)
        return dest
    from tools.build_furniture import build as build_furniture
    furniture=build_furniture(package, offline='--offline' in sys.argv)
    names='mew_ui_api pantry mod mk_sidebar game_reader mk_actions mk_details room_labels cat_moves native_moves cat_actions gamepad_input newborn_plan adult_plan newborn_batch ui_skin_data'.split()
    with ThreadPoolExecutor(4) as pool:
        gui_job=pool.submit(compile_imgui,zig,host)
        obj=list(pool.map(compile_one,names))
        gui=gui_job.result()
    run(['cc','-shared','-s',*obj[:2],'-luser32','-lcomctl32','-o',package/'MewKitPantry.dll'],'pantry-link.log')
    run(['c++','-shared','-O1','-fno-sanitize=all','-s',obj[0],*obj[2:],*gui,*furniture,'-lopengl32','-lgdi32','-luser32','-limm32','-ldwmapi','-o',package/'RoomCatList.dll'],'link.log')
    for name in ('RoomCatList.dll','MewKitPantry.dll'):
        # The installer identifies its own builds by digest. Do not let link time
        # alone turn a rebuild into a conflicting plugin. Only our two unsigned outputs.
        path=package/name
        image=bytearray(path.read_bytes())
        pe=int.from_bytes(image[60:64],'little')
        if image[pe:pe+4]!=b'PE\0\0':
            raise ValueError('Invalid compiler output: '+name)
        image[pe+8:pe+12]=bytes(4)
        from tools.check_cpu import verify
        verify(name,bytes(image))
        path.write_bytes(image)
        print(name,hashlib.sha256(image).hexdigest())

if __name__=='__main__':
    if not __debug__ or ('--shared-player' in sys.argv and '--shared-preview' in sys.argv) or set(sys.argv[1:]) - {'--compile','--offline','--shared-preview','--shared-player'}:
        raise ValueError('Use python -m tools.build with assertions enabled')
    import ziglang
    zig=Path(ziglang.__file__).parent/'zig.exe'
    if subprocess.check_output([zig,'version'],text=True).strip()!='0.14.1':
        raise ValueError('Expected Zig 0.14.1')
    os.environ.update(compiler_env())
    new=Game(GAME)
    package.mkdir(parents=True,exist_ok=True)
    with TemporaryDirectory(dir=root/'build') as folder:
        host=Path(folder)
        sdk=host/'vendor/mew-ui-api'
        prepare(host,offline='--offline' in sys.argv)
        os.environ['AIMEWKIT_HOST']=str(host)
        from rooms.generators.assets import generate
        changes=generate(GAME)
        (package/'sidebar.json').write_text(json.dumps(changes),encoding='ascii')
        overlay(new,BINDINGS)
        from tests.player_tables import verify
        verify(work)
        if '--compile' in sys.argv:
            compile_beta()
