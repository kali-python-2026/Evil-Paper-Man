import UnityPy, os, collections
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
base = r"D:\download\kJ4yKG\LastBreath_Data\StreamingAssets\aa\StandaloneWindows64"
f = [x for x in os.listdir(base) if x.startswith("shaders_assets_all")][0]
p = os.path.join(base,f)
env = UnityPy.load(p)
print("files:", list(env.files.keys())[:5])
c = collections.Counter()
for obj in env.objects:
    c[obj.type.name]+=1
print("objects", sum(c.values()), c.most_common(10))
