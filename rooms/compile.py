"""Build all ImGui translation units from the pinned dependency."""
import subprocess
from tools.build import WINDOWS_X64
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

SOURCES = ("imgui", "imgui_draw", "imgui_tables", "imgui_widgets",
           "backends/imgui_impl_win32", "backends/imgui_impl_opengl3")


def compile_imgui(zig, host):
    def compile_one(name):
        obj = host / "build" / (Path(name).name + ".obj")
        subprocess.run([zig, "c++", *WINDOWS_X64, "-std=c++17", "-O1", "-fms-extensions", "-fno-sanitize=all",
                        "-DNDEBUG", "-D_CRT_SECURE_NO_WARNINGS", "-DIMGUI_IMPL_WIN32_DISABLE_GAMEPAD",
                        "-DIMGUI_USE_WCHAR32", "-Ivendor/imgui", "-c", "vendor/imgui/"+name+".cpp",
                        "-o", obj], cwd=host, check=True)
        return obj
    with ThreadPoolExecutor(3) as pool:
        return list(pool.map(compile_one, SOURCES))
