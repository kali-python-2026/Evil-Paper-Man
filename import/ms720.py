import os,subprocess,time
PI="D:/Evil Luce/import/"
PY=r"C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe"
subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
f=open(PI+"log_720b.txt","w",encoding="utf-8",errors="ignore")
subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"],cwd="D:/Evil Luce/x64/Release",stdout=f,stderr=f)
time.sleep(20)
r=subprocess.run([PY,PI+"shot.py",PI+"menu_720.jpg"],capture_output=True,text=True)
print("shot rc",r.returncode,r.stdout[-200:],r.stderr[-200:],flush=True)
time.sleep(1); subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True); f.close()
