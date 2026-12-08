import UnityPy
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
env = UnityPy.load(r"D:\download\kJ4yKG\LastBreath_Data\globalgamemanagers.assets")
n=0
for obj in env.objects:
    if obj.type.name == "Shader":
        tt = obj.read_typetree()
        keys = list(tt.keys())
        name = tt.get("m_ParsedForm",{}).get("m_Name") if isinstance(tt.get("m_ParsedForm"),dict) else None
        print(" keys:", keys[:8], "-> name:", name, "| m_Name:", tt.get("m_Name"))
        n+=1
        if n>=6: break
