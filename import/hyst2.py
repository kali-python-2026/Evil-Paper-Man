# -*- coding: utf-8 -*-
"""迟滞长跑验证：慢转 3°/s 跑 35s（跨过 40°/45°），快转 40°/s 跑 12s（检查 ±180 不再误切）。"""
import os
import subprocess
import sys
import time

PY = sys.executable
EXE = r'D:\Evil Luce\x64\Release\Luce.exe'
WD = r'D:\Evil Luce\x64\Release'
IMP = r'D:\Evil Luce\import'


def run(tag, sweep, hold, shots):
    env = dict(os.environ)
    env.update({'LUCE_ORBIT_PHI': '0.0', 'LUCE_ORBIT_AZ': '0',
                'LUCE_ORBIT_SWEEP': str(sweep), 'LUCE_HYST_DBG': '1'})
    log = open(os.path.join(IMP, f'run_{tag}.txt'), 'w')
    p = subprocess.Popen([EXE], cwd=WD, env=env, stdout=subprocess.DEVNULL, stderr=log)
    time.sleep(13)
    subprocess.run([PY, os.path.join(IMP, 'mouse_btn.py'), '242', '175', 'click'],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(3)
    for i in range(shots):
        subprocess.run([PY, os.path.join(IMP, 'shot.py'), os.path.join(IMP, f'h2_{tag}_{i}.jpg')],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        time.sleep(hold / max(1, shots))
    p.terminate()
    try:
        p.wait(timeout=6)
    except Exception:
        p.kill()
    log.close()
    print('done', tag)


run('slow3', 3, 35, 3)
run('fast40', 40, 12, 2)
