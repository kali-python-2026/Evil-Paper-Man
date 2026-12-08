# -*- coding: utf-8 -*-
"""同一机位（AZ=25）只切换镜像位，判定 bMirror 是否真的生效。"""
import os, subprocess, sys, time
PY = sys.executable
EXE = r'D:\Evil Luce\x64\Release\Luce.exe'
WD = r'D:\Evil Luce\x64\Release'
IMP = r'D:\Evil Luce\import'
for m in (0, 1):
    env = dict(os.environ)
    env.update({'LUCE_ORBIT_PHI': '0.0', 'LUCE_ORBIT_AZ': '25', 'LUCE_ORBIT_SWEEP': '',
                'LUCE_HYST_OFF': '1', 'LUCE_FORCE_MIR': str(m)})
    log = open(os.path.join(IMP, f'run_m{m}.txt'), 'w')
    p = subprocess.Popen([EXE], cwd=WD, env=env, stdout=subprocess.DEVNULL, stderr=log)
    time.sleep(13)
    subprocess.run([PY, os.path.join(IMP, 'mouse_btn.py'), '242', '175', 'click'],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(3)
    subprocess.run([PY, os.path.join(IMP, 'shot.py'), os.path.join(IMP, f'mir_{m}.jpg')],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    p.terminate()
    try:
        p.wait(timeout=6)
    except Exception:
        p.kill()
    log.close()
    print('done mir', m)
