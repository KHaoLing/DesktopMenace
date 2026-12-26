"""Side-by-side A (silhouette layers) and B (per-sample depth), actual C++ pixels."""
import argparse
import base64
import json
from pathlib import Path
import subprocess
import tempfile
from hiss_review import W, FRAMES, VIEWS, rgb, png, grid

def main():
    p=argparse.ArgumentParser()
    p.add_argument("--cxx",default="c++")
    p.add_argument("--out",type=Path,default=Path("hiss-review"))
    a=p.parse_args()
    a.out.mkdir(parents=True,exist_ok=True)
    root=Path(__file__).resolve().parent
    n=W*W*4
    with tempfile.TemporaryDirectory() as tmp:
        exe=Path(tmp)/"review"
        subprocess.run([a.cxx,"-std=c++17","-O2",str(root/"hiss_review.cpp"),"-o",str(exe)],check=True)
        raw=[subprocess.check_output([str(exe),"A"]),subprocess.check_output([str(exe)])]
    assert all(len(x)==FRAMES*VIEWS*n for x in raw)
    def frame(f):
        return [rgb(x[(f*VIEWS+v)*n:(f*VIEWS+v+1)*n]) for x in raw for v in range(VIEWS)]
    def data_uri(f):
        return "data:image/png;base64,"+base64.b64encode(png(W*8,W*2,grid(frame(f),8,2))).decode()
    (a.out/"hiss-ab-comparison.png").write_bytes(png(W*8,W*2,grid(frame(30),8,2)))
    (a.out/"hiss-ab-timeline.png").write_bytes(png(W*8,W*16,grid([im for f in [0,8,16,30,48,54,62,70] for im in frame(f)],8,16)))
    uris=[data_uri(f) for f in range(FRAMES)]
    html="""<!doctype html><html lang=zh-CN><meta charset=utf-8><title>哈气 A/B 对照</title>
<style>body{font:16px system-ui;max-width:1200px;margin:30px auto;padding:0 14px;background:#fafafa;color:#222}img{width:100%;image-rendering:pixelated;display:block}button,select{font:inherit;padding:6px}input{width:100%}.labels{display:grid;grid-template-columns:repeat(8,1fr);text-align:center;font-size:13px}.stage{position:relative}.tag{position:absolute;left:4px;background:#fff;padding:3px 6px;border-radius:4px;font-weight:bold;font-size:14px}.b{top:50%}</style>
<h1>哈气 A/B 实际渲染对照</h1><p>同一造型、同一姿态、同一时间。上排 A：整体前后层；下排 B：逐像素深度。默认 1/4 速。强度逻辑不变。</p>
<div class=labels><span>右 0°</span><span>正面 90°</span><span>左 180°</span><span>背面 270°</span><span>右前 45°</span><span>左前 135°</span><span>左后 225°</span><span>右后 315°</span></div>
<div class=stage><img id=frame><span class=tag>A</span><span class="tag b">B</span></div><p><button id=toggle>暂停</button> <button id=prev>上一帧</button> <button id=next>下一帧</button> <select id=speed><option value=4>1/4 速</option><option value=8>1/8 速</option><option value=1>原速</option></select> <span id=info></span></p><input type=range id=scrub min=0 max=70 value=0>
<script>const frames="""+json.dumps(uris)+""";let i=0,playing=true,timer;const el=x=>document.getElementById(x);function draw(){el('frame').src=frames[i];el('scrub').value=i;el('info').textContent=i+' / 70 · '+Math.round(i*1000/60)+' ms';el('toggle').textContent=playing?'暂停':'播放'}function start(){clearInterval(timer);if(playing)timer=setInterval(()=>{i=(i+1)%frames.length;draw()},1000/60*Number(el('speed').value));draw()}function pause(){playing=false;start()}el('toggle').onclick=()=>{playing=!playing;start()};el('prev').onclick=()=>{i=Math.max(0,i-1);pause()};el('next').onclick=()=>{i=Math.min(frames.length-1,i+1);pause()};el('scrub').oninput=e=>{i=Number(e.target.value);pause()};el('speed').onchange=start;start();</script>"""
    (a.out/"hiss-ab-review.html").write_text(html,encoding="utf-8")
    print("Exported A/B native comparison, 1136 frames.")
if __name__=="__main__":
    main()
