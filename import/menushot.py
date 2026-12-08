import os,subprocess,time
PI="D:/Evil Luce/import/"
PY=r"C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe"
def run(tag,extra=None,wait=16):
    subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
    env=dict(os.environ)
    if extra: env.update(extra)
    f=open(PI+f"log_{tag}.txt","w",encoding="utf-8",errors="ignore")
    subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"],cwd="D:/Evil Luce/x64/Release",env=env,stdout=f,stderr=f)
    time.sleep(wait)
    subprocess.run([PY,PI+"shot.py",PI+f"menu_{tag}.jpg"])
    time.sleep(1); subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True); f.close()
    print("done",tag,flush=True)
run("720")
run("full",{"LUCE_MENU_FULL":"1"})
