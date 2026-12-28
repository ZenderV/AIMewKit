"""Build the player plugin or the opt-in read-only preview."""

import sys
from pathlib import Path
if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from distribution.audit import *
from concurrent.futures import ThreadPoolExecutor
import subprocess

# Reviewed against the two SHA-256 pinned images. Generated guards alone cannot
# distinguish the near-identical NPC functions or a moved structure member.
reviewed={
    0x13dac30:0x1417bd0,0x13c58f0:0x1402860,0x13da9a0:0x1417940,
    0x13c1839:0x13fe779,0x12fbe80:0x1337130,
    0x74da8d:0x76a8bd,0x74e6de:0x76b50e,0x9b8bb0:0x9dd560,
    0xaa80e:0xaf328,0xe1a4c:0xe697c,0xe2de8:0xe7d25,0xe2fd2:0xe7f16,
    0xe3f23:0xe8f18,0xe48c1:0xe98ec,0x2805a9:0x28f4ed,0x2ea8e1:0x2fa51d,
    0x27b9a0:0x28a860,0x27bec0:0x28ad80,0x27c150:0x28b010,
    0x27c320:0x28b1e0,0x27c500:0x28b3c0,0x27c790:0x28b650,
    0x2ef980:0x301200,0x2ef9d0:0x301250,0x2efb9a:0x30141a,
    0xedbbd8:0xf0f230,0xf10158:0xf441c8,0xefe998:0xf32638,
}
if build != 27561992 or set(sys.argv[1:]) - {'--shared-preview', '--compile'}:
    raise ValueError('Expected Steam 27561992 and optional --shared-preview --compile')
preview='--shared-preview' in sys.argv
package=out/('player-0.2.0-dev.1' if preview else 'player-0.1.11')
work=package/'overlay'
objects=package/'obj'
zig=dev/'zigcompiler/ziglang/zig.exe'
os.environ['ZIG_GLOBAL_CACHE_DIR']=str(dev/'cache')
os.environ['ZIG_LOCAL_CACHE_DIR']=str(dev/'obj')

def rip(image,va):
    op=next(dis.disasm(image.read(va,16),va))
    assert any(x.type==cs.x86.X86_OP_MEM and x.mem.base==cs.x86.X86_REG_RIP for x in op.operands)
    return va+op.size+op.disp

sites={}
def site(address):
    return sites[address] if build in (27557204,27561992) else address

def mappings():
    if not __debug__:raise ValueError('Run with assertions enabled')
    old,new=Game(stable),Game(beta)
    results=resolve_sdk(new)
    assert {k for k,v in results.items() if 'error' in v}=={'MEW_RVA_MEWDIRECTOR_SINGLETON'}
    if build in (27557204,27561992):
        from distribution.compat.patch_27557204 import relocate
        reference,extra=relocate(new)
        sites.update(extra)
        table={k:reference[k] for k in reviewed}
    else:table=dict(reviewed)
    for k,v in results.items():
        if 'beta' not in v:continue
        if v['old']<65536:assert v['old']==v['beta'],k
        else:table[v['old']]=v['beta']
    checks=json.loads((out/'native.json').read_text())
    assert len(checks)==98
    for k,check in checks.items():
        addr=int(k,16)
        if 'beta' in check:
            target=int(check['beta'],16)
            p=pattern(old,addr,check['length'])
            assert new.resolve(p)==[target] and old.resolve(p)==[addr],k
            assert table.setdefault(addr,target)==target
        assert addr in table,k
    if build in (27557204,27561992):assert table==reference,'cross-check failed'
    assert len(set(table.values()))==len(table)
    for source,ref in [(0xeb350,0x13dac30),(0xe1a4c,0x13dac30),(0x229f9d,0x13c58f0),
                       (0x2efa05,0xedbbd8),(0x986e52,0x13c1839)]:
        assert rip(old,source)==ref and rip(new,table[source])==table[ref]
    for image,f in [(old,lambda x:x),(new,table.__getitem__)]:
        assert rip(image,f(0x986e52)+9)==f(0x12fbe80)
        assert rip(image,f(0x1e8fb4)+5)==f(0x13da9a0)
        assert image.read(f(0xefe998),11)==b'house_food\0'
        assert image.read(f(0xedbbd8),5)==b'poop\0'
        assert image.read(rip(image,f(0x27a451)),7)==b'steven\0'
        loc=struct.unpack('<Q',image.read(f(0xf10158)-8,8))[0]-0x140000000
        desc=struct.unpack('<I',image.read(loc+12,4))[0]
        assert image.read(desc+16,19)==b'.?AVHouse@glaiel@@\0'
        for r,n in [(0x9b8bb0,15),(0x986ee0,15),(0xa20710,15),(0xbbef00,15),(0xbbeae0,16),
                    *[(v['old'],results[k+'_STOLEN_BYTES']['old']) for k,v in results.items() if k+'_STOLEN_BYTES' in results]]:
            assert sum(i.size for i in dis.disasm(image.read(f(r),n),f(r)))==n,hex(r)
        for npc,r in enumerate([0x27bc20,0x27bec0,0x27b9a0,0x27c790,0x27c150,0x27c320,0x27c500]):
            code=list(dis.disasm(image.read(f(r),485),f(r)))
            if npc>1:assert any(i.mnemonic=='mov' and i.op_str=='edx, '+str(npc) for i in code),npc
            if npc==1:assert any(i.op_str=='edx, r9d' for i in code)
    # Dead flag at +0x7ac excludes all regular recipients except NPC 6.
    assert new.read(site(0x285408),23)==bytes.fromhex('44 0f b6 8f ac 07 00 00 45 84 c9 74 0a 41 83 f8 06 0f 85 ac 01 00 00')
    assert new.read(site(0x2856f1),4)==bytes.fromhex('41 0f b6 c1')
    assert new.read(site(0x285426+33),4).startswith(b'\x41\x83\xf8\x06')
    for k,member in [(0xaa80e,0x58),(0xe2de8,0x6f0),(0xe2fd2,0xc10),(0xe3f23,0xbc0),
                     (0xe48c1,0xc50),(0x2ea8e1,0x6c),(0x2efb9a,0x320)]:
        assert next(dis.disasm(new.read(table[k],16),table[k])).disp==member,hex(k)
    for x in (0x2ef980,0x2ef9d0):
        assert any(i.disp==0x318 for i in dis.disasm(new.read(table[x],24),table[x]))
    for a,b,offset in [(0xecc8d,0xf219d,0x4460),(0x2853f1,0x294961,0x4460),
                       (0x3bdff0,0x3d7310,0x4460),(0x2ead98,0x2faac8,0x3f00),
                       (0x1e5dab,0x1ef4bb,0x3f00)]:
        for image,ref,value in [(old,a,offset),(new,site(b),offset+0x20)]:
            i=next(dis.disasm(image.read(ref,16),ref))
            assert i.mnemonic=='mov' and i.disp==value
    return old,new,table

def overlay(old,new,table):
    work.mkdir(parents=True,exist_ok=True)
    objects.mkdir(exist_ok=True)
    from rooms.source_tree import headers
    import rooms.integrate as integrate # pinned SHA check and local generated translation units
    from rooms.generators.favor_tables import generate_favor
    catalog=root/'build/beta-27557204' if build==27561992 else out
    npc_tables=generate_favor(catalog/'catalog/data/npc_favor_unlocks.gon',beta=True)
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
        assert old.read(r,len(before))==before,hex(r)
        return m[0].replace(m[2],''.join('\\x%02x'%x for x in new.read(table[r],len(before))))
    def native(m):
        r=int(m[1],16)
        assert bytes(int(x,16) for x in m[2].split(','))==old.read(r,16)
        return m[0].replace(m[2],', '.join('0x%02X'%x for x in new.read(table[r],16)))
    src=host/'src'
    files=[*src.iterdir(),*(host/'build').glob('*.inl'),*(host/'build').glob('*.hpp'),
           *headers(),
           *(sdk/'src/native').glob('mew_ui_api.*'),root/'pantry/pantry.c',
           *(host/'build'/name for name in ('mk_details.cpp','mk_sidebar.cpp','mk_actions.cpp','mod.cpp'))]
    for path in files:
        if not path.is_file() or path.suffix not in ('.cpp','.inl','.hpp','.h','.c') or path.name.startswith(('test','instrumented')):continue
        body=path.read_text(encoding='utf8')
        if path.name in npc_tables:body=npc_tables[path.name]
        if (path.name!='mod.cpp' or path.parent==host/'build'):
            from distribution.ui.player_overlay import customize
            body=customize(path.name,body)
        if path.name=='night_native.inl':
            # Pinned beta only. Verify NPCOffice::init uses "exitbutton"
            # for this Button and stores that result at owner + 0x90.
            assert new.read(site(0x28f926),3)==bytes.fromhex('48 8d 15')
            assert new.read(rip(new,site(0x28f926)),11)==b'exitbutton\x00'
            call=next(dis.disasm(new.read(site(0x28f946),5),site(0x28f946)))
            assert call.mnemonic=='call' and call.operands[0].imm==site(0x99d8b0)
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
            assert new.read(rip(new,site(0x91259a)),7)==b'dialog\0'
            if new.read(rip(new,site(0x912615)),20)!=b'dialog_and_autopass\0':
                raise ValueError('NPC autopass changed')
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
        stamp,size={27388741:(1797273533,22757376),27557204:(1797805985,22749184),27561992:(1797825745,22749184)}[build]
        body=body.replace('25143593',str(build)).replace('1788629477u',f'{stamp}u').replace('22495232u',f'{size}u')
        lines=[]
        for line in body.splitlines(keepends=True):
            code,sep,comment=line.partition('//')
            lines.append(re.sub(r'0x[\da-fA-F]+',addr,code)+sep+comment)
        dest=work/path.name
        content=''.join(lines).encode('utf8')
        if not dest.exists() or dest.read_bytes()!=content:dest.write_bytes(content)
    (package/'addresses.json').write_text(json.dumps({hex(k):hex(v) for k,v in sorted(table.items())},indent=2))

def compile_beta():
    def run(args,log):
        with (objects/log).open('wb') as f:
            p=subprocess.run([zig,*args],cwd=host,stdout=f,stderr=f)
        if p.returncode:raise RuntimeError((objects/log).read_text(encoding='utf8',errors='replace')[-1800:])
    def compile_one(name):
        c=name in ['mew_ui_api','pantry']
        dest=objects/(name+'.obj')
        src=work/(name+('.c' if c else '.cpp'))
        deps=[src,*work.glob('*.hpp'),*work.glob('*.inl'),*work.glob('*.h'),Path(__file__)]
        if dest.exists() and all(p.stat().st_mtime_ns<dest.stat().st_mtime_ns for p in deps):
            return dest
        cmd=['cc'] if c else ['c++','-std=c++17']
        if not c:cmd.extend(['-DMK_BETA_PURE','-DMK_PLAYER'])
        if preview and not c:cmd.extend(['-DMK_PX_SHARED','-DMK_PX_PREVIEW'])
        run([*cmd,'-O1','-fms-extensions','-fno-sanitize=all','-DNDEBUG','-D_CRT_SECURE_NO_WARNINGS',
             '-DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD','-DIMGUI_USE_WCHAR32','-I'+str(work),'-Ivendor/imgui',
             '-Ivendor/mew-ui-api/src/native','-c',src,'-o',dest],name+'.log')
        print(name,flush=True)
        return dest
    names='mew_ui_api pantry mod mk_sidebar game_reader mk_actions mk_details room_labels cat_moves native_moves cat_actions gamepad_input newborn_plan adult_plan newborn_batch ui_skin_data'.split()
    with ThreadPoolExecutor(3) as pool:obj=list(pool.map(compile_one,names))
    run(['cc','-shared','-s',*obj[:2],'-luser32','-lcomctl32','-o',package/'MewKitPantry.dll'],'pantry-link.log')
    gui=[host/'build'/(n+'.obj') for n in 'imgui imgui_draw imgui_tables imgui_widgets imgui_impl_win32 imgui_impl_opengl3'.split()]
    run(['c++','-shared','-O1','-fno-sanitize=all','-s',obj[0],*obj[2:],*gui,'-lopengl32','-lgdi32','-luser32','-limm32','-ldwmapi','-o',package/'RoomCatList.dll'],'link.log')
    for path in package.glob('*.dll'):print(path.name,hashlib.sha256(path.read_bytes()).hexdigest())

if __name__=='__main__':
    overlay(*mappings())
    if '--compile' in sys.argv:compile_beta()
