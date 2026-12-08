import subprocess, os, time
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'
exe, cwd, mouse, shot = r'D:\Evil Luce\x64\Release\Luce.exe', r'D:\Evil Luce\x64\Release', r'D:\Evil Luce\import\mouse_btn.py', r'D:\Evil Luce\import\shot.py'
cases = [('p40', {'LUCE_ORBIT_AZ': '40', 'LUCE_ORBIT_PHI': '0.0'}),
         ('n40', {'LUCE_ORBIT_AZ': '-40', 'LUCE_ORBIT_PHI': '0.0'}),
         ('p40m0', {'LUCE_ORBIT_AZ': '40', 'LUCE_ORBIT_PHI': '0.0', 'LUCE_FORCE_MIR': '0'})]
for tag, extra in cases:
    env = dict(os.environ); env.update(extra)
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    time.sleep(3)
    p = subprocess.Popen([exe], cwd=cwd, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(13)
    subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
    time.sleep(4)
    subprocess.run([PY, shot, rf'D:\Evil Luce\import\mm_{tag}.jpg'], capture_output=True)
    p.terminate()
    print(tag, 'ok')
