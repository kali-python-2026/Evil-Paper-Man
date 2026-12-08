# -*- coding: utf-8 -*-
# 把固定摆放的 高草丛 / 花 / 矮草丛 全部删掉：实例行 + 它们的模型加载块
# 只留世界区块随机生成的那几套（geom 12 / 14 / 22）和地面（geom 0 / 23 / 24 / 25）
import io, sys

P = r'D:\Evil Luce\Luce\Luce.cpp'
src = io.open(P, encoding='utf-8', newline='').read()
orig = src


def drop_lines(text, token, expect, note):
    global src
    lines = src.split('\n')
    hits = [i for i, ln in enumerate(lines) if token in ln]
    if len(hits) != expect:
        print('ABORT %s: token=%r 命中 %d 行（期望 %d）' % (note, token, len(hits), expect))
        for i in hits:
            print('   %d: %s' % (i + 1, lines[i]))
        sys.exit(1)
    for i in reversed(hits):
        print('  del %d: %s' % (i + 1, lines[i].strip()[:60]))
        del lines[i]
    src = '\n'.join(lines)


def drop_block(text, expect, note):
    global src
    n = src.count(text)
    if n != expect:
        print('ABORT %s: 命中 %d 次（期望 %d）' % (note, n, expect))
        sys.exit(1)
    src = src.replace(text, '')
    print('  removed block: %s' % note)


# 1) 实例行
drop_lines(src, ', 8, 8 }, //', 4, '固定高草丛实例')      # shape 8 material 8
drop_lines(src, ', 13, 4 }, //', 6, '固定花实例')          # shape 13 material 4
drop_lines(src, ', 21, 8 }, //', 6, '固定矮草丛实例')      # shape 21 material 8

# 2) 实例行前面的注释
drop_lines(src, '// 高草丛：两格高', 1, '高草丛注释')
drop_lines(src, '// 花：一格高的十字面片', 1, '花注释')
drop_lines(src, '// 矮草丛：方块方舟风格', 1, '矮草丛注释')

# 3) 三套模型加载块（连注释一起）
drop_block('''        EnGine::LoadOrBuildMeshBuffers(device, EnGine::MeshPath("tall_grass").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GenerateTallGrass(v, i, 2.0f, 0.9f); },
            geom[8].vbuf, geom[8].ibuf, geom[8].indexCount);

''', 1, 'tall_grass 加载块')

drop_block('''        // 花：一格高、宽 0.9 的十字面片（和世界里生成的花同一套模型，只是这里摆在相机近处给人看清）
        EnGine::LoadOrBuildMeshBuffers(device, EnGine::MeshPath("flower").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { EnGine::GenerateFlower(v, i, 1.0f, 0.9f); },
            geom[13].vbuf, geom[13].ibuf, geom[13].indexCount);

''', 1, 'flower 加载块')

drop_block('''        // 矮草丛：原点一丛（4 片外叶 + 1 片中心叶），静态那几丛按实例摆位/缩放；世界里的走合批
        EnGine::LoadOrBuildMeshBuffers(device, EnGine::MeshPath("grass_tuft").c_str(),
            [](std::vector<Vertex>& v, std::vector<uint32_t>& i) { GenerateGrassTuft(v, i); },
            geom[21].vbuf, geom[21].ibuf, geom[21].indexCount);

''', 1, 'grass_tuft 加载块')

# 4) 顺带把 Seq 5 里那几行"看，这里摆在近处"的说明改掉（只改注释，不影响代码）
src = src.replace(
    '        // 高草丛：两格高的十字面片，material 4 = 哑光 + alpha 裁剪（片元着色器里 discard 掉空白像素）\n',
    '')

if src == orig:
    print('NO CHANGE')
    sys.exit(1)

io.open(P, 'w', encoding='utf-8', newline='').write(src)
print('PATCH OK  %d -> %d 行' % (orig.count('\n') + 1, src.count('\n') + 1))
