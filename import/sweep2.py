import subprocess, os, time
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'
exe, cwd, mouse, shot = r'D:\Evil Luce\x64\Release\Luce.exe', r'D:\Evil Luce\x64\Release', r'D:\Evil Luce\import\mouse_btn.py', r'D:\Evil Luce\import\shot.py'
azs = [0, 20, 30, 35, 40, 45, 50, 60]
for az in azs:
    env = dict(os.environ)
    env['LUCE_ORBIT_AZ'] = str(az); env['LUCE_ORBIT_PHI'] = '0.0'; env['LUCE_DBG_VIEW'] = '1'
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    err = rf'D:\Evil Luce\import\e{az}.txt'
    with open(err, 'w') as f:
        p = subprocess.Popen([exe], cwd=cwd, env=env, stdout=subprocess.DEVNULL, stderr=f)
        time.sleep(9)
        subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
        time.sleep(2)
        subprocess.run([PY, shot, rf'D:\Evil Luce\import\b{az}.jpg'], capture_output=True)
    p.terminate()
    v = [l.strip() for l in open(err, encoding='utf-8', errors='ignore') if '[view]' in l]
    print(az, v[-1] if v else 'NO LOG')
print('done')
