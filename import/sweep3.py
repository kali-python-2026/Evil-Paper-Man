import subprocess, os, time
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'
exe, cwd, mouse, shot = r'D:\Evil Luce\x64\Release\Luce.exe', r'D:\Evil Luce\x64\Release', r'D:\Evil Luce\import\mouse_btn.py', r'D:\Evil Luce\import\shot.py'
cases = [(40, '0'), (40, '1'), (40, '2'), (0, '1'), (0, '2')]
for az, fv in cases:
    env = dict(os.environ)
    env['LUCE_ORBIT_AZ'] = str(az); env['LUCE_ORBIT_PHI'] = '0.0'
    env['LUCE_FORCE_VI'] = fv
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    p = subprocess.Popen([exe], cwd=cwd, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(9)
    subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
    time.sleep(2)
    subprocess.run([PY, shot, rf'D:\Evil Luce\import\f{az}_{fv}.jpg'], capture_output=True)
    p.terminate()
    print(az, fv, 'ok')
print('done')
