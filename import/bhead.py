import struct, os
p = r"D:\download\kJ4yKG\LastBreath_Data\StreamingAssets\aa\StandaloneWindows64\shaders_assets_all_b5d31ee6588ed634e669b03b39dee99a.bundle"
d = open(p,"rb").read(96)
print(d[:16])
# UnityFS header: signature(8) version(4) unityVersion(4s) unityRevision(4s) size(8) compressedBlocksInfoSize(4) uncompressedBlocksInfoSize(4) flags(4)
sig = d[:8].decode("latin1")
ver = struct.unpack(">I", d[8:12])[0]
uver = d[12:20].decode("latin1")
siz = struct.unpack(">q", d[20:28])[0]
ci = struct.unpack(">I", d[28:32])[0]
ui = struct.unpack(">I", d[32:36])[0]
flags = struct.unpack(">I", d[36:40])[0]
print("sig",sig,"ver",ver,"uver",uver,"size",siz,"ci",ci,"ui",ui,"flags",hex(flags))
