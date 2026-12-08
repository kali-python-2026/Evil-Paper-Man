import os,subprocess,time,sys
PI="D:/Evil Luce/import/"
def run(az,name,phi="0.0"):
    subprocess.run(["taskkill","/F","/IM","Luce.exe"],capture_output=True)
    env=dict(os.environ); env["LUCE_ORBIT_AZ"]=str(az); env["LUCE_ORBIT_PHI"]=phi; env["LUCE_HYST_OFF"]="1"
    subprocess.Popen(["D:/Evil Luce/x64/Release/Luce.exe"],cwd="D:/Evil Luce/x64/Release",env=env)
    time.sleep(14)
    subprocess.run(["C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe",PI+"mouse_btn.py","242","175","click"])
    time.sleep(3)
    subprocess.run(["C:/Users/Administrator/AppData/Local/Doubao/User Data/sandbox_runtime/bases/fa694f517e5995233c80a9a8db5212c2/python/python.exe",PI+"shot.py",PI+name])
    print("shot",name,flush=True)
for az,n in [(0,"v3_az0.jpg"),(45,"v3_az45.jpg"),(78,"v3_az78.jpg"),(-45,"v3_azn45.jpg")]:
    run(az,n)
