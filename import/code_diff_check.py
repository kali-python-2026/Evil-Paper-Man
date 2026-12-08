"""比对两个源文件在"去掉注释和空白"之后是否完全一致。

用途：给已有代码批量补注释时，保证只插入了注释行，没有动过一行业务代码。
支持 // 行注释、/* */ 块注释，字符串与字符字面量里的 // 不当注释处理。
"""
import re
import sys


def strip_comments(text: str) -> str:
    out = []
    i = 0
    n = len(text)
    while i < n:
        c = text[i]
        if c == '"' or c == "'":
            quote = c
            out.append(c)
            i += 1
            while i < n:
                ch = text[i]
                out.append(ch)
                if ch == "\\" and i + 1 < n:
                    out.append(text[i + 1])
                    i += 2
                    continue
                i += 1
                if ch == quote:
                    break
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "/":
            while i < n and text[i] != "\n":
                i += 1
            continue
        if c == "/" and i + 1 < n and text[i + 1] == "*":
            i += 2
            while i + 1 < n and not (text[i] == "*" and text[i + 1] == "/"):
                i += 1
            i += 2
            continue
        out.append(c)
        i += 1
    return "".join(out)


def normalize(text: str) -> str:
    code = strip_comments(text)
    lines = []
    for line in code.splitlines():
        line = re.sub(r"[ \t]+", " ", line).strip()
        if line:
            lines.append(line)
    return "\n".join(lines)


def main():
    old_path, new_path = sys.argv[1], sys.argv[2]
    a = normalize(open(old_path, encoding="utf-8-sig").read())
    b = normalize(open(new_path, encoding="utf-8-sig").read())
    if a == b:
        print("CODE-IDENTICAL")
        return 0
    al, bl = a.splitlines(), b.splitlines()
    print("MISMATCH  old=%d lines new=%d lines" % (len(al), len(bl)))
    shown = 0
    for i in range(min(len(al), len(bl))):
        if al[i] != bl[i]:
            lo = max(0, i - 3)
            for k in range(lo, min(len(al), i + 3)):
                print("  old %5d | %s" % (k + 1, al[k]))
            for k in range(lo, min(len(bl), i + 3)):
                print("  new %5d | %s" % (k + 1, bl[k]))
            print("  " + "-" * 60)
            shown += 1
            if shown >= 3:
                break
    return 1


if __name__ == "__main__":
    sys.exit(main())
