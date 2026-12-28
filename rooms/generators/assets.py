"""Build local UI assets with the pinned upstream tools, reading only the user's copy."""
from pathlib import Path
import subprocess
import sys

here = Path(__file__).resolve().parents[1]
host = here.parent / 'build/dev/RoomCatList'
game = here.parents[1] / '本体文件'
if __name__ == '__main__':
    for task in ['check_native_api', 'build_sidebar_swf','build_trait_catalog','build_marker_icons','build_ui_theme']:
        f = host/'tools'/f'{task}.py'
        code = f.read_text(encoding='utf8')
        for old in ('ROOT.parents[1]', 'Path(__file__).resolve().parents[3]'):
            code = code.replace(old,'Path('+repr(str(game))+')')
        command = 'import sys; sys.path.insert(0,"tools"); __file__='+repr(str(f))+';exec(compile(sys.stdin.read(),__file__,"exec"))'
        subprocess.run([sys.executable,'-X','utf8','-c',command],input=code.encode(),cwd=host,check=True)
