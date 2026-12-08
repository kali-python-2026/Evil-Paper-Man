P = r'D:\Evil Luce\OutPut\Learn\New_Rasterize_three\Common.h'
s = open(P, 'r', encoding='utf-8', newline='').read()

a = s.index('const float fx = std::sin(inst.yaw)')
s = s[:a] + 'const float fx = -std::sin(inst.yaw), fz = -std::cos(inst.yaw);   // 角色正面朝向' + s[s.index('\n', a):]

b = s.index('朝 +Z')
s = s[:b] + '朝 -Z（相机默认站 -Z 侧看门面），所以 f = (-sin, -cos)' + s[s.index('。', b) + 1:]

open(P, 'w', encoding='utf-8', newline='').write(s)
print('OK')
