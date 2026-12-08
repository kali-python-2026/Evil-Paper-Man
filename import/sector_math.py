import math
# 纸片人在 (-0.70, 0.30)，yaw = 0 → 正面朝 -Z
dx0, dz0 = -0.70, 0.30
fx, fz = -math.sin(0.0), -math.cos(0.0)

for ang_deg in range(0, 361, 30):
    a = math.radians(ang_deg)
    # 相机绕角色转一圈（半径 4），ang=0 时相机站在角色正前方（-Z 侧）
    camx = dx0 + 4.0 * math.sin(a) * 0.0 + 4.0 * 0.0
    # 用极坐标：0° = -Z 方向
    camx = dx0 + 4.0 * math.sin(-a)
    camz = dz0 - 4.0 * math.cos(a)
    vx, vz = camx - dx0, camz - dz0
    ln = math.hypot(vx, vz)
    vx, vz = vx / ln, vz / ln
    front = fx * vx + fz * vz
    sideD = fx * vz - fz * vx
    q = round(math.atan2(sideD, front) / 1.5707963)
    sec = 2 if (q >= 2 or q <= -2) else (1 if q == 1 else (3 if q == -1 else 0))
    print('%3d度  相机(%+.2f,%+.2f)  front=%+.2f q=%+d -> 扇区 %d' % (ang_deg, camx, camz, front, q, sec))
