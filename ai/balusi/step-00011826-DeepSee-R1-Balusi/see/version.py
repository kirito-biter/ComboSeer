"""训练和评测共用的引擎版本标识。摘要只计算引擎源码和资源定义，不采集用户或主机信息。"""
import hashlib
from functools import lru_cache
from pathlib import Path
from paths import ENGINE

ROOT=Path(__file__).resolve().parents[1]
@lru_cache(None)
def engine_id():
    root=ENGINE
    files=[root/"CMakeLists.txt"]
    for sub in ("src","include","resources","third_party"):
        files.extend(p for p in (root/sub).rglob("*") if p.is_file() and p.suffix in
                     (".c",".cc",".cpp",".h",".hpp",".inl",".inc",".json",".cmake"))
    h=hashlib.sha256()
    for path in sorted(files,key=lambda p:tuple(p.relative_to(root).parts)):
        h.update(path.relative_to(root).as_posix().encode()+b"\0")
        h.update(hashlib.sha256(path.read_bytes()).digest())
    return h.hexdigest()

def check_version(c,file):
    actual=c.get("engine_sha256")
    if actual!=engine_id():
        raise ValueError(f"引擎源码摘要不匹配，存档 {file} 为 {actual}，当前为 {engine_id()}。"
                         "从头开训，或显式指定 --init-weights 仅迁移权重。")

if __name__=="__main__":
    print(engine_id())
