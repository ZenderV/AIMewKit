"""Read-only version checks for the local RoomCatList / MewUI port."""
from pathlib import Path
import hashlib, json, os, re, struct, sys

root=Path(__file__).resolve().parents[1]
dev=root/'build/dev'
host=dev/'RoomCatList'
sdk=host/'vendor/mew-ui-api'
sys.path[:0]=[str(sdk/'re_tools'),str(dev/'port-tools')]
import update_mew_ui_api_offsets as api
import capstone as cs
stable=root.parent/'本体文件/Mewgenics.exe'

if not __package__:
    sys.path.insert(0, str(root))

from distribution.dev_game import GAME as steam  # historical name used by the beta tools
beta=steam/'Mewgenics.exe'
build=int(os.environ.get('MEWKIT_BUILD','27561992'))
images={27561992:'75fd129bd50cb7fc056530032f8846166795baed48b3a0a745fc3e1ddb230428',
        27388741:'f6cb94028a1c77fc29d48a0c6a1f5e1fd05dd810638913399e52b387c4f115b9',
        27557204:'44e46bd5796aac2f290dc6abff8493d932c0b8423b324c258e64b8803501e9d2'}
out=root/f'build/beta-{build}'
hashes={stable:'4127cd6a792ae528bca6f65a8873dd61789591937d87656c2b586a5e30eb77ea',
        beta:images[build]}

class Game(api.PeImage):
    def __init__(self,path):
        super().__init__(path)
        if hashlib.sha256(self.data).hexdigest()!=hashes[path]:raise ValueError('Unexpected game build '+str(path))
        self.text=next(s for s in self.sections if s.name=='.text')
        self.code=self.get_section_bytes(self.text)
    def read(self,rva,n):
        i,_=self.rva_to_file_offset(rva)
        return self.data[i:i+n]
    def resolve(self,pattern):
        return [i+self.text.virtual_address for i in api.find_pattern(self.code,*pattern)]

dis=cs.Cs(cs.CS_ARCH_X86,cs.CS_MODE_64)
dis.detail=True
def pattern(game,rva,size):
    data=game.read(rva,size+16)
    mask=[True]*size
    length=0
    for i in dis.disasm(data,rva):
        if i.address>=rva+size:break
        length+=i.size
        def ignore(offset,n):
            for j in range(i.address-rva+offset,min(size,i.address-rva+offset+n)):mask[j]=False
        if i.group(cs.CS_GRP_BRANCH_RELATIVE):ignore(i.imm_offset,i.imm_size)
        if any(op.type==cs.x86.X86_OP_MEM and op.mem.base==cs.x86.X86_REG_RIP for op in i.operands):
            ignore(i.disp_offset,i.disp_size)
    if length<size:return None
    return data[:size],mask

def resolve_sdk(new):
    header=sdk/'src/native/mew_ui_api.h'
    definitions=header.read_text(encoding='utf8')
    config=api.load_signatures(sdk/'re_tools/mew_ui_api_signatures.json')
    api.validate_signature_coverage(header,config)
    results={}
    for name,sig in config['symbols'].items():
        original=int(re.search(r'^\s*#define\s+'+name+r'\s+(0x[\da-fA-F]+|\d+)',definitions,re.M)[1],0)
        try:v=api.resolve_symbol(new,name,sig).value
        except (RuntimeError,ValueError) as exc:
            results[name]={'old':original,'error':str(exc)[:155]}
        else:results[name]={'old':original,'beta':v}
    return results

def run():
    old,new=Game(stable),Game(beta)
    out.mkdir(parents=True,exist_ok=True)
    results=resolve_sdk(new)
    (out/'sdk.json').write_text(json.dumps(results,indent=2),encoding='utf8')
    print('MewUI',len(results),'unresolved',sum('error' in s for s in results.values()),flush=True)
    guards=(host/'src/native_signatures.generated.hpp').read_text()
    entries={int(a,16):name for a,name in re.findall(r'\{0x([0-9A-F]+), \{[^}]+\}, "([^"]+)"',guards)}
    for rva in [0xe1a4c,0xeac97,0xead3e,0xeb350,0xd72da,0xd732f,0x229f9d,0xa0d3da,0x3a6c3d,
                0x2ef980,0x2ef9d0,0x2efa05,0x2efb9a,0x1e36e0,0x1e8fb4,0x206099,0x20680f]:
        entries.setdefault(rva,hex(rva))
    report={}
    for addr,name in entries.items():
        item=report[hex(addr)]={'name':name}
        for n in [80,48,32,20,15]:
            p=pattern(old,addr,n)
            if not p or sum(p[1])<10:continue
            candidates=new.resolve(p)
            if len(candidates)==1 and old.resolve(p)==[addr]:
                item.update(beta=hex(candidates[0]),length=n)
                break
    (out/'native.json').write_text(json.dumps(report,indent=2),encoding='utf8')
    print('Native',len(report),'unresolved',[(k,v['name']) for k,v in report.items() if 'beta' not in v])
if __name__=='__main__':run()
