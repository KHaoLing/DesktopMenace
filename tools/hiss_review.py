"""Export a review using the current C++ renderer, not an approximation.
No external Python packages required. GIF is optional if Pillow is available.
"""
import argparse
import base64
import json
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

W = 112
FRAMES = 71
VIEWS = 8
BG = (226, 230, 234)

def rgb(raw):
    out = bytearray()
    for b, g, r, a in struct.iter_unpack("BBBB", raw):
        out.extend((min(255, r + BG[0] * (255-a) // 255),
                    min(255, g + BG[1] * (255-a) // 255),
                    min(255, b + BG[2] * (255-a) // 255)))
    return bytes(out)

def png(w, h, data):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind+body))
    rows = b"".join(b"\0" + data[y*w*3:(y+1)*w*3] for y in range(h))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w,h,8,2,0,0,0)) + chunk(b"IDAT",zlib.compress(rows,9)) + chunk(b"IEND",b"")

def grid(images, cols, rows):
    return b"".join(b"".join(images[row*cols+col][y*W*3:(y+1)*W*3]
                            for col in range(cols))
                    for row in range(rows) for y in range(W))

def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cxx", default="c++")
    p.add_argument("--out", type=Path, default=Path("hiss-review"))
    a = p.parse_args()
    root = Path(__file__).resolve().parent
    a.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        exe = Path(tmp) / "review"
        subprocess.run([a.cxx, "-std=c++17", "-O2", str(root/"hiss_review.cpp"), "-o", str(exe)], check=True)
        raw = subprocess.check_output([str(exe)])
    n = W*W*4
    assert len(raw) == FRAMES*VIEWS*n
    images = [[rgb(raw[(f*VIEWS+v)*n:(f*VIEWS+v+1)*n]) for v in range(VIEWS)] for f in range(FRAMES)]
    tiles = [grid(frame,4,2) for frame in images]
    uris = ["data:image/png;base64,"+base64.b64encode(png(W*4,W*2,t)).decode() for t in tiles]
    times = [0, 8, 16, 30, 48, 54, 62, 70]
    sheet = grid([images[f][v] for f in times for v in range(VIEWS)],8,len(times))
    (a.out/"hiss-contact-sheet.png").write_bytes(png(W*8,W*len(times),sheet))
    (a.out/"hiss-review.html").write_text("""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<title>DesktopMenace 原版哈气逐帧检查</title>
<style>body{font:16px system-ui;max-width:1000px;margin:30px auto;padding:0 14px;background:#fafafa;color:#222}
img{width:100%;image-rendering:pixelated;display:block}button,select,input{font:inherit;padding:6px}input{width:100%;box-sizing:border-box}.labels{display:grid;grid-template-columns:repeat(4,1fr);text-align:center;font-size:14px}</style>
<h1>原版哈气 · 8 个朝向</h1><p>直接调用 live_rig.h / pose.h。固定朝向、姜黄色猫、静止姿态进入哈气，0.90 秒结束，前后各按运行时 260ms 姿态插值。无鼠标跟踪。60Hz 取样，默认 1/4 速。</p>
<div class="labels"><span>0° 右</span><span>90° 下 / 正面</span><span>180° 左</span><span>270° 上 / 背面</span></div><img id="frame" alt="八方向哈气原始渲染"><div class="labels"><span>45°</span><span>135°</span><span>225°</span><span>315°</span></div>
<p><button id="toggle">暂停</button> <button id="prev">上一帧</button> <button id="next">下一帧</button> <select id="speed"><option value="4">1/4 速</option><option value="8">1/8 速</option><option value="1">原速</option></select> <span id="info"></span></p>
<input id="scrub" type="range" min="0" max="70" value="0"><p>重点检查背面喷气线是否穿过头、背部标记是否盖住身体，以及尾部和耳朵标记是否始终固定在屏幕方向。</p>
<p>静态拆解图：hiss-contact-sheet.png，列为 0°, 90°, 180°, 270°, 45°, 135°, 225°, 315°；行对应 0, 133, 267, 500, 800, 900, 1033, 1167 ms。仅放大像素，未重绘。</p>
<script>const frames="""+json.dumps(uris)+""";let i=0,playing=true,timer;const el=id=>document.getElementById(id);function draw(){el('frame').src=frames[i];el('scrub').value=i;el('info').textContent='第 '+i+' 帧 / '+Math.round(i*1000/60)+' ms';el('toggle').textContent=playing?'暂停':'播放'}function start(){clearInterval(timer);if(playing)timer=setInterval(()=>{i=(i+1)%frames.length;draw()},1000/60*Number(el('speed').value));draw()}function pause(){playing=false;start()}el('toggle').onclick=()=>{playing=!playing;start()};el('prev').onclick=()=>{i=Math.max(0,i-1);pause()};el('next').onclick=()=>{i=Math.min(frames.length-1,i+1);pause()};el('scrub').oninput=e=>{i=Number(e.target.value);pause()};el('speed').onchange=start;start();</script></html>""",encoding="utf-8")
    try:
        from PIL import Image
    except ImportError:
        pass
    else:
        frames = [Image.frombytes("RGB",(W*4,W*2),t).resize((W*8,W*4),Image.Resampling.NEAREST) for t in tiles]
        frames[0].save(a.out/"hiss-slow.gif",save_all=True,append_images=frames[1:],duration=67,loop=0,disposal=2)
    print("Exported native hiss review: 71 time samples, 8 headings.")

if __name__ == "__main__":
    main()
