import subprocess, os, time
PY = r'C:\Users\Administrator\AppData\Local\Doubao\User Data\sandbox_runtime\bases\fa694f517e5995233c80a9a8db5212c2\python\python.exe'
exe, cwd, mouse, shot = r'D:\Evil Luce\x64\Release\Luce.exe', r'D:\Evil Luce\x64\Release', r'D:\Evil Luce\import\mouse_btn.py', r'D:\Evil Luce\import\shot.py'
cases = ['none', '0', '1']
for fm in cases:
    env = dict(os.environ)
    env['LUCE_ORBIT_AZ'] = '40'; env['LUCE_ORBIT_PHI'] = '0.0'
    if fm != 'none':
        env['LUCE_FORCE_MIR'] = fm
    subprocess.run(['taskkill', '/F', '/IM', 'Luce.exe'], capture_output=True)
    time.sleep(2)
    p = subprocess.Popen([exe], cwd=cwd, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    time.sleep(11)
    subprocess.run([PY, mouse, '242', '175', 'click'], capture_output=True)
    time.sleep(3)
    subprocess.run([PY, shot, rf'D:\Evil Luce\import\mir_{fm}.jpg'], capture_output=True)
    p.terminate()
    print(fm, 'ok')
