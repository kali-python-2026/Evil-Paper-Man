# -*- coding: utf-8 -*-
import io, shutil
w = r"D:\Evil Luce\OutPut\Learn\New_Rasterize_three\MAIN Library\Window.cpp"
shutil.copyfile(w, w + ".before_id")
s = io.open(w, encoding="utf-8").read()

def rep(old, new, tag):
    global s
    assert s.count(old) == 1, tag + " count=" + str(s.count(old))
    s = s.replace(old, new)

# 1) 结构体加 id
rep('''        std::string name = "未命名存档";
        float       x = 0.0f, y = 0.0f, z = 0.0f;''',
    '''        std::string id;                 // 存档编号：0000-0000-0001 / 0000-0000-0002
        std::string name = "未命名存档";
        float       x = 0.0f, y = 0.0f, z = 0.0f;''', "struct")

# 2) 编号生成函数（放在 ArchiveDir 后面）
rep('''    static std::string ArchiveDir(int index)
    {
        return std::string(kSaveWorldRoot) + "/" + kArchivePrefix + std::to_string(index);
    }''',
    '''    static std::string ArchiveDir(int index)
    {
        return std::string(kSaveWorldRoot) + "/" + kArchivePrefix + std::to_string(index);
    }

    // 存档编号：第 1 个 0000-0000-0001，第 2 个 0000-0000-0002（前两段固定，尾段是目录序号）
    static std::string ArchiveId(int index)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "0000-0000-%04d", index);
        return std::string(buf);
    }''', "archivedir")

# 3) 解析 id，缺就按序号补
rep('''            if (key == "name")        info.name = val;''',
    '''            if (key == "id")          info.id = val;
            else if (key == "name")   info.name = val;''', "parse-id")

rep('''        info.index = index;
        info.exists = true;
        return info;''',
    '''        info.index = index;
        if (info.id.empty()) info.id = ArchiveId(index);   // 老存档没写 id 就按序号补
        info.exists = true;
        return info;''', "fill-id")

# 4) 保存时写 id
rep('''        f << "slot=" << outIndex << "\\n";''',
    '''        f << "slot=" << outIndex << "\\n";
        f << "id=" << ArchiveId(outIndex) << "\\n";''', "write-id")

# 5) 面板：最后保存只留时间；第四行显示编号
rep('''            box.rowValues[2] = "存档 " + std::to_string(sv.index) + " · " + stamp;
            box.statusText = "已同步";''',
    '''            box.rowValues[2] = stamp;                                  // 只留时间，编号单独占第四行
            box.statusText = sv.id;                                    // 0000-0000-000N
            box.hasSave = true;''', "refresh")

rep('''            box.rowValues[2] = "还没有存档";
            box.statusText = "未保存";''',
    '''            box.rowValues[2] = "还没有存档";
            box.statusText = "0000-0000-0000";      // 还没分配编号
            box.hasSave = false;''', "refresh2")

io.open(w, "w", encoding="utf-8", newline="\n").write(s)
print("window id ok")
