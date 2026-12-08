# -*- coding: utf-8 -*-
"""静态读 PE 头 Subsystem 字段 + 动态 AttachConsole 带错误码。"""
import struct, os, subprocess, time, ctypes

EXE = r"D:\Evil Luce\x64\Release"
SUB = {1: "NATIVE", 2: "WINDOWS(GUI,无控制台)", 3: "CONSOLE(有黑窗)"}

def pe_subsystem(path):
    with open(path, "rb") as f:
        d = f.read(0x200)
    e_lfanew = struct.unpack_from("<I", d, 0x3C)[0]
    assert d[e_lfanew:e_lfanew+4] == b"PE\0\0"
    opt = e_lfanew + 4 + 20
    magic = struct.unpack_from("<H", d, opt)[0]
    sub = struct.unpack_from("<H", d, opt + 68)[0]
    return magic, sub

for n in ("Luce.exe", "Start_Game.exe"):
    p = os.path.join(EXE, n)
    magic, sub = pe_subsystem(p)
    print("%-16s size=%d  PE32+=%s  Subsystem=%d %s" % (
        n, os.path.getsize(p), magic == 0x20b, sub, SUB.get(sub, "?")), flush=True)

k32 = ctypes.WinDLL("kernel32", use_last_error=True)
print("\n--- 动态验证 ---")
for n in ("Luce.exe", "Start_Game.exe"):
    pr = subprocess.Popen([os.path.join(EXE, n)], cwd=EXE,
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(10)
    k32.FreeConsole()
    ctypes.set_last_error(0)
    ok = k32.AttachConsole(pr.pid)
    err = ctypes.get_last_error()
    if ok:
        k32.FreeConsole()
    print("%-16s AttachConsole=%s err=%d(%s)" % (
        n, bool(ok), err,
        {0: "成功=有控制台", 5: "ACCESS_DENIED", 6: "INVALID_HANDLE=没有控制台", 87: "INVALID_PARAMETER"}.get(err, "?")), flush=True)
    pr.kill(); time.sleep(0.8)
