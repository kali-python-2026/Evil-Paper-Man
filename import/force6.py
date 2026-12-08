import os,subprocess,time
PI="D:/Evil Luce/import/"
PY="C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe"
def run(vi,mir,name):
    subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
    env=dict(os.environ); env["LUCE_ORBIT_AZ"]="0"; env["LUCE_ORBIT_PHI"]="0.02"
    env["LUCE_FORCE_VI"]=str(vi); env["LUCE_FORCE_MIR"]=str(mir)
    subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"],cwd="D:/Evil Luce/x64/Release",env=env)
    time.sleep(14)
    subprocess.run([PY,PI+"mouse_btn.py","242","175","click"])
    time.sleep(3)
    subprocess.run([PY,PI+"shot.py",PI+name])
    print("shot",name,flush=True)
for vi in (0,1,2):
    for mir in (0,1):
        run(vi,mir,f"fv{vi}_{mir}.jpg")
