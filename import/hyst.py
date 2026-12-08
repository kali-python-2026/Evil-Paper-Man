# -*- coding: utf-8 -*-
"""验收脚本：① 新图集（32×32×320 层）四角度静态出图；② 慢转/快转下切图迟滞的日志与截图。"""
import os
import subprocess
import sys
import time

PY = sys.executable
EXE = r'D:\Evil Luce\x64\Release\Luce.exe'
WD = r'D:\Evil Luce\x64\Release'
IMP = r'D:\Evil Luce\import'


def launch(tag, extra):
    env = dict(os.environ)
    for k, v in extra.items():
        env[k] = str(v)
    log = open(os.path.join(IMP, f'run_{tag}.txt'), 'w')
    p = subprocess.Popen([EXE], cwd=WD, env=env, stdout=subprocess.DEVNULL, stderr=log)
    time.sleep(13)
    subprocess.run([PY, os.path.join(IMP, 'mouse_btn.py'), '242', '175', 'click'],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(3)
    return p, log


def stop(p, log):
    p.terminate()
    try:
        p.wait(timeout=6)
    except Exception:
        p.kill()
    log.close()


def shot(name):
    r = subprocess.run([PY, os.path.join(IMP, 'shot.py'), os.path.join(IMP, name)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print('shot failed', name, r.stdout[-300:], r.stderr[-300:])


# ① 四角度静态（关迟滞，直接看当前方位角该用哪个视图）
for az in (0, 25, 50, 80):
    p, log = launch(f'az{az}', {'LUCE_ORBIT_PHI': '0.0', 'LUCE_ORBIT_AZ': az, 'LUCE_ORBIT_SWEEP': '', 'LUCE_HYST_OFF': '1'})
    shot(f'az_{az}.jpg')
    stop(p, log)
    print('done az', az)

# ② 迟滞：慢转 3°/s 与快转 40°/s，各拍 4 帧
for tag, sw in (('slow', 3), ('fast', 40)):
    p, log = launch(f'sw{tag}', {'LUCE_ORBIT_PHI': '0.0', 'LUCE_ORBIT_AZ': '0', 'LUCE_ORBIT_SWEEP': sw, 'LUCE_HYST_DBG': '1'})
    for i in range(4):
        shot(f'sw_{tag}_{i}.jpg')
        time.sleep(0.5)
    stop(p, log)
    print('done sweep', tag)
print('all done')
