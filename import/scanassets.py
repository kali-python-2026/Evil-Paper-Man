import re, sys, os, collections
kw = ["sdf","distance","parallax","displace","toon","ramp","spine","billboard","impostor","matcap",
      "hair","character","enemy","face","outline","shadow","sprite","flipbook","voxel","rim"]
files = [r"D:\download\kJ4yKG\LastBreath_Data\resources.assets",
         r"D:\download\kJ4yKG\LastBreath_Data\globalgamemanagers.assets",
         r"D:\download\kJ4yKG\LastBreath_Data\sharedassets0.assets"]
pat = re.compile(rb"[ -~]{6,120}")
for f in files:
    print("=====", os.path.basename(f), os.path.getsize(f))
    hits = collections.Counter()
    samples = {}
    with open(f,"rb") as fp:
        data = fp.read()
    for m in pat.finditer(data):
        s = m.group().decode("ascii","ignore")
        low = s.lower()
        for k in kw:
            if k in low:
                hits[k]+=1
                samples.setdefault(k,[])
                if len(samples[k])<6 and s not in samples[k]:
                    samples[k].append(s)
    for k,v in hits.most_common():
        print(f"  {k}: {v}")
        for s in samples[k][:6]:
            print("      ", s[:100])
