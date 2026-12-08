# -*- coding: utf-8 -*-
import os, subprocess, sys, time
PY = sys.executable
EXE = r'D:\Evil Luce\x64\Release\Luce.exe'
WD = r'D:\Evil Luce\x64\Release'
IMP = r'D:\Evil Luce\import'
env = dict(os.environ)
env.update({'LUCE_ORBIT_PHI': '0.0', 'LUCE_ORBIT_AZ': '0', 'LUCE_ORBIT_SWEEP': '3',
            'LUCE_DBG_VIEW': '1', 'LUCE_HYST_DBG': '1'})
log = open(os.path.join(IMP, 'run_dbg2.txt'), 'w')
p = subprocess.Popen([EXE], cwd=WD, env=env, stdout=subprocess.DEVNULL, stderr=log)
time.sleep(13)
subprocess.run([PY, os.path.join(IMP, 'mouse_btn.py'), '242', '175', 'click'],
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(10)
subprocess.run([PY, os.path.join(IMP, 'shot.py'), os.path.join(IMP, 'dbg_run.jpg')],
               stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
time.sleep(2)
p.terminate()
try:
    p.wait(timeout=6)
except Exception:
    p.kill()
log.close()
print('ok')
