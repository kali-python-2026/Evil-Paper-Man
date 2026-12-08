# -*- coding: utf-8 -*-
import io, shutil

p = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\World_Stream.h"
shutil.copyfile(p, p + ".before_archives")
s = io.open(p, encoding="utf-8").read()

# ---------- 1) WriteFile / ReadFile 拆出"按完整路径"的版本 ----------
old = '''        // ---------- 文件读写 ----------
        bool WriteFile(const std::string& name, const std::vector<WorldChunk>& chunks)
        {
            std::ofstream f(Path(name), std::ios::binary | std::ios::trunc);
            if (!f) { SDL_Log("[world] 写盘失败: %s", Path(name).c_str()); return false; }
'''
new = '''        // ---------- 文件读写 ----------
        bool WriteFile(const std::string& name, const std::vector<WorldChunk>& chunks)
        {
            return WriteFileAbs(Path(name), chunks);
        }

        // 按完整路径写：存档目录（Save World/World archive N/world.world）用这个
        bool WriteFileAbs(const std::string& file, const std::vector<WorldChunk>& chunks)
        {
            std::ofstream f(file, std::ios::binary | std::ios::trunc);
            if (!f) { SDL_Log("[world] 写盘失败: %s", file.c_str()); return false; }
'''
assert s.count(old) == 1, "writefile"
s = s.replace(old, new)

old2 = '''        std::vector<WorldChunk> ReadFile(const std::string& name)
        {
            std::vector<WorldChunk> out;
            std::ifstream f(Path(name), std::ios::binary);
            if (!f) return out;
'''
new2 = '''        std::vector<WorldChunk> ReadFile(const std::string& name)
        {
            return ReadFileAbs(Path(name));
        }

        // 按完整路径读：存档目录里的 world.world
        std::vector<WorldChunk> ReadFileAbs(const std::string& file)
        {
            std::vector<WorldChunk> out;
            std::ifstream f(file, std::ios::binary);
            if (!f) return out;
'''
assert s.count(old2) == 1, "readfile"
s = s.replace(old2, new2)

# ---------- 2) 读档用：整批装回内存 ----------
old3 = '''        // ---------- 每帧调用：走满 20 格就做一次流式更新 ----------'''
new3 = '''        // ---------- 读档用：把存档里的区块整批装回内存 ----------
        // 同时把"上次更新位置"对齐到相机，免得刚读档就被流式规则当成走远了把区块换出
        void RestoreAll(const std::vector<WorldChunk>& chunks, float camX, float camZ)
        {
            if (chunks.empty()) return;
            loaded = chunks;
            lastX = camX;
            lastZ = camZ;
            primed = true;
            SDL_Log("[world] 已装回存档区块 %zu 个（%zu 格）", loaded.size(), CountBlocks());
        }

        // ---------- 每帧调用：走满 20 格就做一次流式更新 ----------'''
assert s.count(old3) == 1, "restore"
s = s.replace(old3, new3)

io.open(p, "w", encoding="utf-8", newline="\n").write(s)
print("world_stream ok")
