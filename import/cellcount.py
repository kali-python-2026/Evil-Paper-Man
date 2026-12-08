from PIL import Image
import numpy as np
Image.MAX_IMAGE_PIXELS = None
im = Image.open(r'D:\Evil Luce\x64\Release\textures\sdf_char.png').convert('RGBA')
a = np.asarray(im)[:, :, 3]
CW, CH, COLS, ROWS, LPV = 320, 480, 27, 27, 240
for v in range(3):
    used = []
    for i in range(LPV):
        idx = v * LPV + i
        cx, cy = idx % COLS, idx // COLS
        blk = a[cy * CH:(cy + 1) * CH, cx * CW:(cx + 1) * CW]
        used.append(int(blk.max()))
    nz = [i for i, m in enumerate(used) if m > 0]
    print(f'v{v}: nz_count={len(nz)} first_empty={next((i for i,m in enumerate(used) if m==0), None)} last_nz={nz[-1] if nz else None} gaps={[i for i in range(nz[-1]+1) if used[i]==0] if nz else []}')
