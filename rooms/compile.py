"""Local Windows build of the RoomCatList extension. Does not install or run the mod."""
import os, subprocess, sys
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor


if not __package__:
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from rooms.source_tree import include_args
root=Path(__file__).resolve().parent
dev=root.parent/'build/dev'
host=dev/'RoomCatList'
zig=dev/'zigcompiler/ziglang/zig.exe'
os.environ['ZIG_GLOBAL_CACHE_DIR']=str(dev/'cache')
os.environ['ZIG_LOCAL_CACHE_DIR']=str(dev/'obj')
out=host/'build'
out.mkdir(exist_ok=True)
def run(args):
    return subprocess.run([str(zig),*args],cwd=host,check=True)

def compile_one(source):
    name=Path(source).stem
    cmd=['c++','-std=c++17'] if source.endswith('cpp') else ['cc']
    obj=f'build/{name}.obj'
    if name not in ('mod','mk_details','mk_sidebar','mk_actions') and (host/obj).exists() and (host/obj).stat().st_mtime>(host/source).stat().st_mtime:
        return obj
    args=[*cmd,'-O1','-fms-extensions','-fno-sanitize=all','-DNDEBUG','-D_CRT_SECURE_NO_WARNINGS','-DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD','-DIMGUI_USE_WCHAR32','-Ivendor/imgui','-Ivendor/mew-ui-api/src/native','-Isrc',*include_args(root),'-c',source,'-o',obj]
    if name=='mod':args.insert(1,'-Ibuild')
    with (out/(name+'.log')).open('wb') as f:
        result=subprocess.run([str(zig),*args],cwd=host,stdout=f,stderr=f)
    print(name,result.returncode,flush=True)
    return obj if result.returncode==0 else None

if __name__=='__main__':
    sources=['vendor/mew-ui-api/src/native/mew_ui_api.c']
    sources += ['src/'+p+'.cpp' for p in 'ui_skin_data game_reader room_labels cat_details native_sidebar cat_moves native_moves cat_actions native_actions gamepad_input newborn_plan adult_plan newborn_batch'.split()]
    sources += ['vendor/imgui/'+p+'.cpp' for p in 'imgui imgui_draw imgui_tables imgui_widgets backends/imgui_impl_win32 backends/imgui_impl_opengl3'.split()]
    if 'prep' not in sys.argv:
        import rooms.integrate as integrate
        sources[sources.index('src/cat_details.cpp')]='build/mk_details.cpp'
        sources[sources.index('src/native_sidebar.cpp')]='build/mk_sidebar.cpp'
        sources[sources.index('src/native_actions.cpp')]='build/mk_actions.cpp'
        sources.append('build/mod.cpp')
    with ThreadPoolExecutor(3) as pool:objs=list(pool.map(compile_one,sources))
    if not all(objs):sys.exit(1)
    if 'prep' not in sys.argv:
        run(['c++','-shared','-O1','-fno-sanitize=all','-s',*objs,'-lopengl32','-lgdi32','-luser32','-limm32','-ldwmapi','-o','build/RoomCatList.dll'])
