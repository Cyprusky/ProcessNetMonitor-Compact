"""Build a local Windows x64 plugin against two pinned GitHub inputs."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import urllib.request
import zipfile

from apply_changes import apply

ROOT = Path(__file__).resolve().parent
REV = "e71a1575036ba80ae11b41e284284aca3d879cf3"
UPSTREAM = (
    f"https://codeload.github.com/deYangar/ProcessNetMonitor/zip/{REV}",
    "a56a138d7b32195e76ac8e2933c154eeefd91a602a63bcea310cb80bab65ef92",
)
INTERFACE = (
    "https://raw.githubusercontent.com/zhongyang219/TrafficMonitor/V1.86/include/PluginInterface.h",
    "1760d2cdf15da70a567bff367e79e470a8ee6ab33084c19a0e61a50153958f9b",
)
HOST = (
    "https://github.com/zhongyang219/TrafficMonitor/releases/download/V1.86/TrafficMonitor_V1.86_x64_Lite.zip",
    "d9774a64268f952b5cb88a1eead399f863f7d4ab64e945f19c096fed89cc1145",
)
HOST_LICENSE = (
    "https://raw.githubusercontent.com/zhongyang219/TrafficMonitor/V1.86/LICENSE",
    "7523fa7601abdf090a91ca365d3a768e5418292dc151038d0629e67240a33fe6",
)
EXE_HASH = "6a907d36c3edbef14a4c10d7f6d9ae9585026fe9c361885c9e8fcf2254633c43"
UNITS = ("capture", "plugin_main", "tooltip_popup", "opacity_preview", "detail_window",
         "etw_capture", "ip_geo", "signature", "i18n")
LIBS = ("iphlpapi ws2_32 gdi32 user32 shell32 dwmapi advapi32 tdh msimg32 "
        "ole32 uuid comctl32").split()


def fetch(spec):
    url, expected = spec
    print("Fetching", url.rsplit("/", 1)[-1], flush=True)
    with urllib.request.urlopen(url, timeout=90) as response:
        data = response.read(16 * 1024 * 1024)
    if hashlib.sha256(data).hexdigest() != expected:
        raise ValueError("Dependency checksum mismatch. Stopping before extraction.")
    return data


def prepare(work):
    prefix = f"ProcessNetMonitor-{REV}/plugin/src/"
    src = work / "src"
    src.mkdir()
    with zipfile.ZipFile(io.BytesIO(fetch(UPSTREAM))) as archive:
        for name in archive.namelist():
            if name.startswith(prefix) and not name.endswith("/"):
                dst = (src / name[len(prefix):]).resolve()
                if not dst.is_relative_to(src):
                    raise ValueError("Invalid source path")
                dst.parent.mkdir(exist_ok=True, parents=True)
                dst.write_bytes(archive.read(name))
    (src / "PluginInterface.h").write_bytes(fetch(INTERFACE))
    for name in ("compact_data.inl", "compact_view.inl", "compact_actions.inl",
                 "compact_confirmation.inl", "compact_dialog.rc2"):
        shutil.copyfile(ROOT / name, src / name)
    apply(src)


def build(work, test):
    tools = {name: shutil.which(name + ".exe") for name in ("cl", "link", "rc")}
    if not all(tools.values()):
        raise SystemExit("Use an x64 Native Tools Command Prompt with MSVC and Windows SDK.")
    flags = ["/nologo", "/c", "/O2", "/EHsc", "/MT", "/std:c++17", "/utf-8",
             "/DUNICODE", "/D_UNICODE", "/DWIN32_LEAN_AND_MEAN", "/D_WINDLL",
             "/D_WIN32_WINNT=0x0A00", "/Isrc", "/guard:cf", "/Gy"]
    link_flags = ["resource.res", *(lib + ".lib" for lib in LIBS), "/MACHINE:X64",
                  "/OPT:REF", "/OPT:ICF", "/DYNAMICBASE", "/NXCOMPAT", "/guard:cf"]
    def run(*args):
        subprocess.run(args, cwd=work, check=True)
    run(tools["rc"], "/nologo", "/c65001", "/Isrc", "/fo", "resource.res", r"src\resource.rc")
    run(tools["cl"], *flags, "/MP4", *(f"src/{u}.cpp" for u in UNITS))
    objects = [u + ".obj" for u in UNITS]
    run(tools["link"], "/nologo", "/DLL", "/OUT:ProcessNetMonitor.dll", *objects, *link_flags)
    if test:
        shutil.copyfile(ROOT / "test.cpp", work / "test.cpp")
        run(tools["cl"], *flags, "test.cpp")
        objects.remove("plugin_main.obj")
        run(tools["link"], "/nologo", "/SUBSYSTEM:CONSOLE", "/OUT:test.exe",
            "test.obj", *objects, *link_flags)
        run(str(work / "test.exe"))
    return (work / "ProcessNetMonitor.dll").read_bytes()


def add_entry(archive, name, data):
    entry = zipfile.ZipInfo(name)
    entry.compress_type = zipfile.ZIP_DEFLATED
    entry.create_system = 0
    entry.external_attr = 32
    archive.writestr(entry, data)


def portable(plugin, host, host_license):
    """Create a fresh package in memory. Never read an existing installation."""
    if hashlib.sha256(host_license).hexdigest() != HOST_LICENSE[1]:
        raise ValueError("Unexpected TrafficMonitor license")
    if hashlib.sha256(host).hexdigest() != HOST[1]:
        raise ValueError("Unexpected TrafficMonitor archive")
    options = dict(popup_enabled=True, show_speed_items=True, geo_enabled=False,
                   debug_logs=False, crash_dump=False, refresh_ms=500)
    ini = ("[general]\r\ncheck_update_when_start = false\r\n"
           "[config]\r\nshow_task_bar_wnd = true\r\nhide_main_window = 1\r\n"
           "show_notify_icon = true\r\n[task_bar]\r\nshow_tool_tip = true\r\n")
    buffer = io.BytesIO()
    with zipfile.ZipFile(io.BytesIO(host)) as upstream, zipfile.ZipFile(buffer, "w") as output:
        exe = upstream.read("TrafficMonitor/TrafficMonitor.exe")
        if hashlib.sha256(exe).hexdigest() != EXE_HASH:
            raise ValueError("Unexpected host executable")
        for entry in upstream.infolist():
            if not entry.is_dir():
                add_entry(output, entry.filename, upstream.read(entry))
        add_entry(output, "TrafficMonitor/global_cfg.ini", "[config]\r\nportable_mode = true\r\n")
        add_entry(output, "TrafficMonitor/config.ini", ini)
        add_entry(output, "TrafficMonitor/plugins/ProcessNetMonitor.dll", plugin)
        add_entry(output, "TrafficMonitor/plugins/ProcessNetMonitor/settings.json",
                  json.dumps(options, indent=2) + "\n")
        license_text = (ROOT / "LICENSE").read_text(encoding="utf-8")
        add_entry(output, "TrafficMonitor/licenses/TrafficMonitor.txt", host_license)
        add_entry(output, "TrafficMonitor/licenses/Compact.txt", license_text)
        add_entry(output, "TrafficMonitor/licenses/ProcessNetMonitor.txt",
                  "ProcessNetMonitor v1.20.0 (upstream)\n"
                  "https://github.com/deYangar/ProcessNetMonitor/tree/v1.20.0\n"
                  "License identifier in plugin/src/plugin_main.cpp (TMI_COPYRIGHT) is MIT.\n\n"
                  + license_text.replace("2026 ProcessNetMonitor Compact contributors", "deYangar"))
        add_entry(output, "使用说明.txt", (
            "ProcessNetMonitor Compact  ·  Windows x64\r\n\r\n"
            "1. 请先退出正在运行的 TrafficMonitor，完整解压到独立、可信且可写的文件夹。\r\n"
            "2. 双击 TrafficMonitor 文件夹中的 TrafficMonitor.exe。\r\n"
            "3. 鼠标停在任务栏网速条上，点上传或下载切换排序，点查看详细打开进程明细。\r\n\r\n"
            "鼠标移到进程行可点 ×，确认后只结束所选 PID。强制结束可能丢失未保存的内容。\r\n"
            "如提示缺少 MFC 或 VC++ DLL，请从微软官网下载并安装 x64 运行库，再打开程序。\r\n"
            "https://aka.ms/vc14/vc_redist.x64.exe\r\n\r\n"
            "浮窗顶部跟随任务栏，进程列表单独采样。完整的 ETW 统计可能需要管理员权限。\r\n"
            "程序运行后会在本机保存设置和流量记录，请只分享原始压缩包。\r\n\r\n"
            "官方主程序 TrafficMonitor V1.86 x64 Lite，作者 zhongyang219，EXE 未修改。\r\n"
            "https://github.com/zhongyang219/TrafficMonitor/releases/tag/V1.86\r\n"
            "插件基于 deYangar 的 ProcessNetMonitor v1.20.0 修改。许可及署名见 TrafficMonitor/licenses。\r\n"
        ).encode("utf-8-sig"))
    return buffer.getvalue()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--test", action="store_true", help="Run local tests with synthetic samples")
    parser.add_argument("--portable", action="store_true", help="Include the official host in a local zip")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory(prefix="pnm-") as tmp:
        work = Path(tmp).resolve()
        prepare(work)
        plugin = build(work, args.test)
        products = {"ProcessNetMonitor.dll": plugin}
        if args.portable:
            products["TrafficMonitor-Compact-x64.zip"] = portable(plugin, fetch(HOST), fetch(HOST_LICENSE))
        dist = ROOT / "dist"
        dist.mkdir(exist_ok=True)
        for name, data in products.items():
            with (dist / name).open("xb") as file:
                file.write(data)
            print(name, hashlib.sha256(data).hexdigest())


if __name__ == "__main__":
    main()
