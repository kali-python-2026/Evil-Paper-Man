import os,subprocess,time
PI="D:/Evil Luce/import/"
PY="C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe"
def run(az,final,tag):
    subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
    env=dict(os.environ); env["LUCE_ORBIT_AZ"]=str(az); env["LUCE_ORBIT_PHI"]="0.02"
    env["LUCE_SDFFINAL"]="1" if final else "0"
    f=open(f"D:/Evil Luce/import/log_{tag}.txt","w",encoding="utf-8",errors="ignore")
    subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"],cwd="D:/Evil Luce/x64/Release",env=env,stdout=f,stderr=f)
    time.sleep(14)
    subprocess.run([PY,PI+"mouse_btn.py","242","175","click"])
    time.sleep(4)
    subprocess.run([PY,PI+"shot.py",PI+f"sf_{tag}.jpg"])
    time.sleep(1); subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
    f.close(); print("done",tag,flush=True)
run(0,True,"f0"); run(45,True,"f45"); run(-80,True,"fn80"); run(0,False,"base0")
