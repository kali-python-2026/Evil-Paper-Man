import re, os
p = r"D:\download\kJ4yKG\LastBreath_Data\il2cpp_data\Metadata\global-metadata.dat"
d = open(p,"rb").read()
print("size", len(d))
pat = re.compile(rb"[ -~]{4,80}")
kw = ["Toon","toon","Ramp","SDF","Sdf","Parallax","Billboard","Spine","Spine","Outline","Hair","Face","Skin","MatCap","Sprite","Cutout","Character","RoleBody","PlayerBody"]
uniq = {}
for m in pat.finditer(d):
    s = m.group().decode("ascii","ignore")
    for k in kw:
        if k in s:
            uniq.setdefault(k, set())
            if len(uniq[k]) < 40: uniq[k].add(s)
for k in kw:
    if k in uniq:
        print("###", k, len(uniq[k]))
        for s in sorted(uniq[k])[:18]: print("   ", s)
