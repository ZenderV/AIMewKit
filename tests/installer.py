"""Exercise the actual unpacked installer without writing to Steam or loading a save."""
import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from tempfile import TemporaryDirectory
from distribution.dependencies import LOADER_DLL
from distribution.package_portable import game,archive as player_zip,name,build,room,pantry,sidebar,NEW,sha
import shutil,subprocess,zipfile,os

with TemporaryDirectory(dir=build,prefix='异机 安装 ') as temp:
    path=Path(temp)
    target=path/'测试 游戏'
    target.mkdir()
    exe=target/'Mewgenics.exe'
    with zipfile.ZipFile(player_zip) as z:
        print('\n'.join(z.namelist()))
        z.extractall(path)
    installer=path/name/'安装养猫助手.exe'
    def run(success):
        status=subprocess.run([installer,exe],timeout=40,capture_output=True)
        assert status.returncode==(0 if success else 1),(status.returncode,status.stderr.decode('utf8','replace'))
    exe.write_bytes(b'bad')
    run(False)
    assert not (target/'mods').exists()
    shutil.copyfile(game/exe.name,exe)
    # Setup opens the archive only via File.OpenRead. Link only in the temp tree.
    archive=target/'resources.gpak'
    try:
        os.link(game/archive.name,archive)
    except OSError:
        shutil.copyfile(game/archive.name,archive)
    conflict=target/'version.dll'
    conflict.write_bytes(b'other')
    run(False)
    assert not (target/'mods').exists() and conflict.read_bytes()==b'other'
    conflict.unlink()
    # A corrupted payload must fail before any destination file is written.
    payload=path/name/'files'/pantry
    original=payload.read_bytes()
    payload.write_bytes(b'invalid')
    run(False)
    assert not (target/'mods').exists() and not conflict.exists()
    payload.write_bytes(original)
    run(True)
    assert sha((target/sidebar).read_bytes())==NEW
    assert (target/room/'RoomCatList.dll').read_bytes()==(build/'RoomCatList.dll').read_bytes()
    assert (target/pantry).read_bytes()==(build/'MewKitPantry.dll').read_bytes()
    assert sha(conflict.read_bytes())==LOADER_DLL
    assert b'Logging=0' in (target/'chainloader.ini').read_bytes()
    for notice in ('AIMewKit','RoomCatList','Dear-ImGui','MewUI-API','Mewjector'):
        assert b'Permission is hereby granted' in (target/room/'licenses'/(notice+'.txt')).read_bytes()
    log=target/room/'MewKit-daily-1.log'
    log.write_text('保留','utf8')
    settings=target/room/('player014-steamcampaign02-' + format(123, '016x') + '.txt')
    settings.write_text('个人设置测试','utf8')
    run(True)
    assert log.read_text('utf8')=='保留'
    dll=target/room/'RoomCatList.dll'
    standalone=path/'单独运行'
    standalone.mkdir()
    uninstall=standalone/'卸载养猫助手.exe'
    shutil.copyfile(installer.with_name(uninstall.name),uninstall)
    def remove(ok=True):
        result=subprocess.run([uninstall,'--uninstall',exe],timeout=30,capture_output=True)
        assert result.returncode==(0 if ok else 1),(result.returncode,result.stderr)
        assert log.read_text('utf8')=='保留' and settings.read_text('utf8')=='个人设置测试'
        assert not list(target.glob('.MewKit-remove-*'))
    cfg=target/'chainloader.ini'
    side=target/sidebar
    supply=target/pantry
    before=dll.read_bytes()
    # Read lock prevents rename after two earlier files were staged.
    with side.open('rb'):
        remove(False)
    assert dll.read_bytes()==before and supply.exists() and side.exists() and conflict.exists()
    dll.write_bytes(b'unrecognized room mod')
    remove(False)
    assert dll.read_bytes()==b'unrecognized room mod' and side.exists() and supply.exists()
    dll.write_bytes(before)
    remove()
    assert not any(f.exists() for f in (dll,conflict,side,supply,cfg))
    assert {f for f in target.rglob('*') if f.is_file()}=={exe,archive,log,settings}
    remove()
    run(True)
    other=target/'mods'/'另一个Mod'/'Another.dll'
    other.parent.mkdir()
    other.write_bytes(b'other')
    remove()
    assert cfg.exists() and conflict.exists() and other.read_bytes()==b'other' and not dll.exists() and not supply.exists()
    run(True)
    other.unlink()
    other.parent.rmdir()
    cfg.write_bytes(b'user config')
    supply.write_bytes(b'user pantry')
    side.write_bytes(b'user sidebar')
    exe.write_bytes(b'new game build')
    remove()
    assert cfg.read_bytes()==b'user config' and conflict.exists() and not dll.exists()
    assert supply.read_bytes()==b'user pantry' and side.read_bytes()==b'user sidebar'
    print('Install, notices, reinstall, rollback, removal and shared loader checks passed.')
