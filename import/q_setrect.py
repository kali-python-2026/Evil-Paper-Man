import json
p=r"D:\Evil Luce\x64\Release\textures\paperdoll_parts.json"
d=json.load(open(p,encoding="utf-8"))
for part in d["parts"]:
    if part["name"]=="arm":
        part["rect"]=[0,0,320,480]
json.dump(d,open(p,"w",encoding="utf-8"),ensure_ascii=False,indent=2)
print("arm rect ->", [q["rect"] for q in d["parts"]])
