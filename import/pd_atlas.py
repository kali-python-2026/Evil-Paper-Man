from PIL import Image
T=r"D:\Evil Luce\x64\Release\textures"
atlas=Image.new("RGBA",(640,960),(0,0,0,0))
atlas.paste(Image.open(rf"{T}\paperdoll_body.png"),(0,0))
atlas.paste(Image.open(rf"{T}\paperdoll_arm.png"),(320,0))
atlas.paste(Image.open(rf"{T}\paperdoll_sash.png"),(0,480))
atlas.save(rf"{T}\paperdoll_atlas.png")
print("atlas", atlas.size, "->", rf"{T}\paperdoll_atlas.png")
