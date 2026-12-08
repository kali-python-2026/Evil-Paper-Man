import subprocess, os, time
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'
exe, cwd, mouse, shot = r'D:\Evil Luce\x64\Release\Luce.exe', r'D:\Evil Luce\x64\Release', r'D:\Evil Luce\import\mouse_btn.py', r'D:\Evil Luce\import\shot.py'
cases = [('front', {}), ('mid40', {'LUCE_ORBIT_AZ': '40', 'LUCE_ORBIT_PHI': '0.0'}),
         ('side80', {'LUCE_ORBIT_AZ': '-80', 'LUCE_ORBIT_PHI': '0.0'}),
         ('up', {'LUCE_ORBIT_AZ': '15', 'LUCE_ORBIT_PHI': '0.52'})]
for tag, extra in cases:
    env = dict(os.environ); env.update(extra)
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    time.sleep(3)
    p = subprocess.Popen([exe], cwd=cwd, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(12)
    subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
    time.sleep(4)
    subprocess.run([PY, shot, rf'D:\Evil Luce\import\fin_{tag}.jpg'], capture_output=True)
    p.terminate()
    print(tag, 'ok')
