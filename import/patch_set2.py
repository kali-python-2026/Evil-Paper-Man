import io

# ---- Window.hpp：加 SET 按钮成员 ----
ph = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Header\Window.hpp"
lines = io.open(ph, encoding="utf-8").read().split("\n")
idx = None
for i, ln in enumerate(lines):
    if "M_undoRect{ 0.0f, 0.0f, 0.0f, 0.0f }" in ln:
        idx = i
        break
assert idx is not None, "hpp anchor"
indent = lines[idx][:len(lines[idx]) - len(lines[idx].lstrip())]
new = [
    "",
    indent + "// 右下角的\"设置\"按钮（SET.png，进游戏后出现）",
    indent + "SDL_GPUTexture* M_setTexNormal = nullptr;",
    indent + "SDL_GPUTexture* M_setTexHover = nullptr;",
    indent + "bool M_setVisible = false;",
    indent + "bool M_setHovered = false;",
    indent + "SDL_FRect M_setRect{ 0.0f, 0.0f, 0.0f, 0.0f };",
]
lines[idx + 1:idx + 1] = new
io.open(ph, "w", encoding="utf-8", newline="\n").write("\n".join(lines))
print("hpp ok")
