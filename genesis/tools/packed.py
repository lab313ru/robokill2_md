"""Pack full-screen art in independent 256-tile blocks for bounded RAM use."""
from pathlib import Path
from tempfile import TemporaryDirectory
from subprocess import run
import os
import numpy as np
from presentation import emit, ROOT

def pack_tiles(f,name,data):
    sdk = Path(os.environ.get("GDK", ROOT.parent / ".local/sdk"))
    raw = np.asarray(data, dtype=">u4").tobytes()
    out = bytearray()
    with TemporaryDirectory() as tmp:
        src, dst = Path(tmp)/"raw", Path(tmp)/"packed"
        for pos in range(0,len(raw),8192):
            src.write_bytes(raw[pos:pos+8192])
            run(["java","-jar",str(sdk/"bin/apj.jar"),"p",str(src),str(dst),"silent"],check=True)
            block = dst.read_bytes()
            out.extend(len(block).to_bytes(2,"big"))
            out.extend(block)
    print(name,len(raw),"->",len(out))
    f.write(f"#define {name}_count {len(raw)//32}\n")
    emit(f,name,out,"u8")
