import UnityPy, os, sys
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
base = r"D:\download\kJ4yKG\LastBreath_Data\StreamingAssets\aa\StandaloneWindows64"
files = [f for f in os.listdir(base) if f.startswith("shaders_assets_all")]
for f in files:
    print("=====", f)
    env = UnityPy.load(os.path.join(base,f))
    names = []
    for obj in env.objects:
        t = obj.type.name
        if t in ("Shader","Material"):
            try:
                d = obj.read()
                n = getattr(d, "m_Name", None) or getattr(d, "name", "?")
                names.append((t,n))
            except Exception as e:
                names.append((t,"ERR "+str(e)[:40]))
    for t,n in names:
        print("  ",t,"|",n)
    print("   count", len(names))
