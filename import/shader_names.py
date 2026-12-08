import UnityPy
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
env = UnityPy.load(r"D:\download\kJ4yKG\LastBreath_Data\globalgamemanagers.assets")
names=[]
for obj in env.objects:
    if obj.type.name == "Shader":
        tt = obj.read_typetree()
        pf = tt.get("m_ParsedForm") or {}
        names.append(pf.get("m_Name","(noname)"))
for n in sorted(names):
    print(n)
print("total", len(names))
