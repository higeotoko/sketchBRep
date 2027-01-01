"""書き出し先に、ほかの人の同名のファイルがある時、聞かずに上書きするか。控え（.bak）は残るか。"""
import os, tempfile
from mcp import Mcp
d = tempfile.mkdtemp(prefix="sbr-fc1-"); m = Mcp(); m.must("create_box", origin=[0, 0, 0], width=1000, depth=1000, height=1000)
for c, ext in (("save", "docx"), ("export_step", "txt"), ("export_ifc", "ifc"), ("export_stl", "stl"), ("export_gltf", "glb"), ("export_brep", "brep")):
    p = f"{d}/precious_{c}.{ext}"; open(p, "w").write("大事な他人のファイル")
    ok, r = m.call(c, path=p); kept = open(p, "rb").read() == "大事な他人のファイル".encode()
    print(c, ext, "成功" if ok else "断り", "そのまま" if kept else "上書きされた", "控え", [x for x in os.listdir(d) if x.startswith(os.path.basename(p) + ".bak")])
