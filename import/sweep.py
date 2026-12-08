import subprocess, sys, os
py = sys.argv[0] if False else None
shot = r'D:\Evil Luce\import\shot.py'
mouse = r'D:\Evil Luce\import\mouse_btn.py'
exe = r'D:\Evil Luce\x64\Release\Luce.exe'
cwd = r'D:\Evil Luce\x64\Release'
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'

azs = [0, 15, 25, 40, 60, 80, 90, 110, 180]
for az in azs:
    env = dict(os.environ)
    env['LUCE_ORBIT_AZ'] = str(az)
    env['LUCE_ORBIT_PHI'] = '0.0'
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    p = subprocess.Popen([exe], cwd=cwd, env=env, stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
    import time
    time.sleep(9)
    subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
    time.sleep(2)
    out = rf'D:\Evil Luce\import\az{az}.jpg'
    subprocess.run([PY, shot, out], capture_output=True)
    print(az, 'ok')
    p.terminate()
print('done')

