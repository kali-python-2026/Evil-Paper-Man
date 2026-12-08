import re, os, glob
pat = re.compile(rb"[ -~]{5,90}")
files = [r"D:\download\kJ4yKG\LastBreath_Data\StreamingAssets\aa\StandaloneWindows64\rolesdependency_assets_assets_art_roles_players_guanjinyifulihui_common_common_98518dedc9bc8320accba8d057fd29bd.bundle",
         r"D:\download\kJ4yKG\LastBreath_Data\StreamingAssets\aa\StandaloneWindows64\shaders_assets_all_b5d31ee6588ed634e669b03b39dee99a.bundle"]
for f in files:
    print("=====", os.path.basename(f)[:60])
    data = open(f,"rb").read()
    seen=set()
    for m in pat.finditer(data):
        s=m.group().decode("ascii","ignore")
        if re.search(r"(?i)toon|ramp|hair|face|body|sdf|parallax|matcap|outline|billboard|spine|skin|cloth|eye|rim", s):
            if s not in seen and len(seen)<120:
                seen.add(s); print("   ", s[:80])
    print("   total uniq", len(seen))
