import UnityPy
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
env = UnityPy.load(r"D:\download\kJ4yKG\LastBreath_Data\globalgamemanagers.assets")
print("--- Shader ---")
for obj in env.objects:
    if obj.type.name == "Shader":
        try:
            d = obj.read()
            print("  ", d.m_Name)
        except Exception as e:
            print("  ERR", str(e)[:50])
print("--- Texture2D ---")
for obj in env.objects:
    if obj.type.name == "Texture2D":
        try:
            d = obj.read()
            print("  ", d.m_Name, d.m_Width, "x", d.m_Height)
        except Exception as e:
            print("  ERR", str(e)[:50])
