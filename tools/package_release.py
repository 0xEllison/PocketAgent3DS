#!/usr/bin/env python3
"""Package only known release files. Never include device config or .tmp/.bak."""
from pathlib import Path
import hashlib
import shutil
import zipfile

root = Path(__file__).resolve().parent.parent
out = root.parent
sd = root / "sdmc/3ds/PocketAgent"
sd.mkdir(parents=True, exist_ok=True)
for name in ("PocketAgent.3dsx", "PocketAgent.smdh"):
    shutil.copyfile(root/name, sd/name)

files = [root/name for name in ("Makefile", "README.md", "LICENSE", ".gitignore", "config.example.json", "PocketAgent.3dsx", "PocketAgent.smdh", "PocketAgent.elf")]
for folder in ("source", "include", "vendor", "romfs", "tools", "licenses"):
    files += [p for p in (root/folder).rglob("*") if p.is_file() and "__pycache__" not in p.parts]
files += list((root/"tests").glob("*.cpp")) + list((root/"tests").glob("*.py"))
files += [p for p in (root/"docs").iterdir() if p.suffix in (".md", ".png", ".jpg", ".txt", ".log")]
files += [sd/name for name in ("PocketAgent.3dsx", "PocketAgent.smdh", "inbox.txt")]
for p in files:
    assert p.is_file() and p.name not in {"config.json", "config.json.tmp", "config.json.bak"}

checksums = root/"SHA256SUMS.txt"
checksums.write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.relative_to(root).as_posix()}\n" for p in sorted(files)),encoding="utf-8")
files.append(checksums)
source = out/"PocketAgent3DS-v0.2.0-project.zip"
install = out/"PocketAgent3DS-v0.2.0-SD.zip"
with zipfile.ZipFile(source,"w",zipfile.ZIP_DEFLATED) as z:
    for p in sorted(files): z.write(p, "PocketAgent3DS/"+p.relative_to(root).as_posix())
with zipfile.ZipFile(install,"w",zipfile.ZIP_DEFLATED) as z:
    for name in ("PocketAgent.3dsx","PocketAgent.smdh","inbox.txt"):
        z.write(sd/name,"3ds/PocketAgent/"+name)
    z.write(root/"config.example.json","3ds/PocketAgent/config.example.json")
    z.write(root/"config.example.json","config.example.json")
    z.write(root/"README.md","README.md")
    z.write(root/"LICENSE","LICENSE")
    z.writestr("安装说明.txt", "Pocket Agent for New 3DS 0.2.0\n\n发布前构建已在 New 3DS 上完成文字对话。升级时只覆盖 PocketAgent.3dsx。\n\n1. 关机后将本包的 3ds 文件夹复制到 SD 卡根目录。\n2. 连接 Wi-Fi，确认主机日期正确，通过已有的 Homebrew Launcher 启动。\n3. 按 Y 设置并保存，或复制同目录 config.example.json 为 config.json，在电脑上填写 url、api_key 和 model。\n4. 按 A 输入，按 X 发送。B 取消，START 退出。\n5. 中文可在电脑编辑 3ds/PocketAgent/inbox.txt（UTF-8），再触摸 SD 导入。\n\n系统键盘不保证支持中文输入；Key 明文保存在 SD 卡配置中，请勿分享配置或备份。\n详细说明见 README.md、docs/VALIDATION.md 和真机验收表。\n")
    for p in (root/"docs").iterdir():
        if p.suffix in (".md", ".png", ".jpg", ".txt", ".log"):z.write(p,"docs/"+p.name)
    for p in (root/"licenses").iterdir():
        if p.is_file():z.write(p,"licenses/"+p.name)
for archive in (source,install):
    with zipfile.ZipFile(archive) as z:
        assert z.testzip() is None
        assert not any(Path(n).name.startswith("config.json") for n in z.namelist())
    print(f"{archive.name}: {archive.stat().st_size} bytes; sha256 {hashlib.sha256(archive.read_bytes()).hexdigest()}")
