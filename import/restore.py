from PIL import Image
T=r"D:\Evil Luce\x64\Release\textures"
a=Image.open(r"D:\Evil Luce\import\bak_atlas_320.png").convert("RGBA")
for n,(x,y) in (("body",(0,0)),("arm",(320,0)),("sash",(0,480))):
    a.crop((x,y,x+320,y+480)).save(rf"{T}\paperdoll_{n}.png")
    print(n,"restored 320x480")
