import UnityPy, collections
UnityPy.config.FALLBACK_UNITY_VERSION = "6000.3.9f1"
for p in [r"D:\download\kJ4yKG\LastBreath_Data\globalgamemanagers.assets",
          r"D:\download\kJ4yKG\LastBreath_Data\resources.assets"]:
    print("=====", p)
    env = UnityPy.load(p)
    c = collections.Counter()
    for obj in env.objects:
        c[obj.type.name]+=1
    print(" objects", sum(c.values()), c.most_common(8))
