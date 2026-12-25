"""Self contained data index for raw/native/UI PNGs. No local file fetch required."""
from pathlib import Path as P
import json,collections,html
d=P("outputs")
before,after=[json.loads((d/x/'pages.json').read_text('utf8')) for x in ['before','after']]
assert [v['id'] for v in before]==[v['id']for v in after]
old={r['id']:r for r in before}
for r in after:
    r['old']=old[r['id']]['ui_diff']
    r['source']='合成字符故障样本' if r['id'] in ('guard','failed','longline') else 'R5d 实板字符回放' if 'cells' in r else '固件命令与原生 RTL'
    r['expected']='原生文字矩形或字符画面 RGB444 逐像素一致'
    r['vga']='NOT RUN'
(d/'matrix.json').write_text(json.dumps(after,ensure_ascii=False,indent=1),'utf8')
doc="""<!doctype html><html lang=zh-CN><meta charset=utf-8><title>R6 · 逐页读数</title>
<style>
body{background:#101624;color:#ecf2fb;font:16px/1.6 "Microsoft YaHei UI",sans-serif;margin:28px auto;max-width:1660px;padding:0 20px}h1{margin:0;font-size:30px}p,small{color:#acbed0}strong,a{color:#7ceaca}
nav{display:flex;gap:10px;align-items:center;flex-wrap:wrap;padding:12px 0}select,button{color:#eff4fb;background:#203148;border:1px solid #465971;padding:8px 15px;border-radius:4px;font:inherit}button{cursor:pointer}button:hover,button.sel{background:#26645d}figure{margin:8px 0;min-width:0}figcaption{font:14px/2.5 Consolas,"Microsoft YaHei";color:#ffbc81}section{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:20px}img{display:block;width:100%;max-width:800px;image-rendering:pixelated}#info{padding:12px 16px;background:#172337}pre{overflow:auto;font:15px/1.5 Consolas,monospace}details{background:#151f30;padding:12px}summary{cursor:pointer}@media(max-width:1000px){section{grid-template-columns:auto}}
</style>
<h1>R6 · 逐页读数</h1><p>192 个固定输入场景　/　选择图片查看 800 × 600 原图　/　实体 VGA 观察未执行</p>
<nav><select id="group"></select><select id="item"></select><button id="prev">←</button><button id="next">→</button><button id="comparison">旧版与新版</button><button id="sampling">原始采样与新版</button><button id="source">原生与新版</button></nav>
<div id="info"></div><section id="photos"></section><details><summary>文字命令和实际字符</summary><pre id="runs"></pre></details>
<p>字形检查包含实际空格。下方数据按四字符绘图批次列出，含位置、宽高、倍率、RGB444 色值与原文。字符页采用 80 × 30 单元。窗口控件单列于 <a href="window/desk001.png">Windows 回放截图</a>。运动背景仍为低清采样，文字差异按原生字框内全部像素计数。</p>
<script>
const rows=DATA, el=id=>document.getElementById(id), g=el("group"), s=el("item");
for(const name of ['全部',...new Set(rows.map(v=>v.group))])g.add(new Option(name,name));
let mode="comparison";
function filter(id){s.innerHTML="";for(let r of rows)if(g.value==="全部"||r.group===g.value)s.add(new Option(r.group+"  /  "+r.id,r.id));if(id)s.value=id;show()}
function show(which){if(which)mode=which;let r=rows.find(v=>v.id===s.value);
el("info").textContent=r.source+"　 |　旧版差异 "+r.old+" px　 |　原始差异 "+r.raw_diff+" px　 |　新版差异 "+r.ui_diff+" / "+r.area+" px　 |　"+r.bytes+" B";
let parts={comparison:["before/",".ui","R5d  ·  默认增强回放"],sampling:["after/","","R6  ·  原始 USB"],source:["after/",".native","R6  ·  原生数字参考"]};
for(let k of Object.keys(parts))el(k).classList.toggle('sel',k===mode);
el("photos").innerHTML=[parts[mode],["after/",".ui","R6  ·  默认增强"]].map(([folder,type,label])=>{let uri=folder+r.id+type+".png";return '<figure><figcaption>'+label+'</figcaption><a href="'+uri+'"><img src="'+uri+'" alt="'+label+'"></a></figure>'}).join("");
el('runs').textContent=r.cells?r.cells.join('\\n'):r.runs.map(v=>JSON.stringify(v)).join('\\n');
}
g.onchange=()=>filter();s.onchange=()=>show();
for(let k of ["comparison","sampling","source"])el(k).onclick=()=>show(k);
function step(n){s.selectedIndex=(s.selectedIndex+n+s.length)%s.length;show()}
el("prev").onclick=()=>step(-1);el("next").onclick=()=>step(1);
filter("negative000");
</script></html>"""
(d/'matrix.html').write_text(doc.replace('DATA',json.dumps(after,ensure_ascii=False).replace('<',r'\u003c')),'utf8')
def table(title):
    return ['# '+title,'','[打开离线对照页](matrix.html) · [逐条记录](matrix.json) · [固件检查](type6.json) · [全部文字框复核](comparison.csv)','',
    '实体 VGA 均为 NOT RUN。191 个常规或边界输入外加故障样本合计 192 个固定场景。图形页取自 C 绘图命令和 Verilator 原生模型，字符页取自旧板实录回放及 3 个构造样本。真实 R6 板端抓取单列。下表单位为文字框内差异像素，包含量化误差和有意遮挡。','',
    '|范围|样本|R5 增强有差异|R6 原始有差异|R6 增强有差异|','|---|---:|---:|---:|---:|']
lines=table('全页面可读性矩阵')
for group in dict.fromkeys(r['group']for r in after):
    cases=[r for r in after if r['group']==group]
    lines.append('|%s|%s|%s|%s|%s|'%(group,len(cases),*[sum(r[k]!=0 for r in cases)for k in ('old','raw_diff','ui_diff')]))
lines+=['','Windows 框架另测 [连接](window/loading.png)、[重连](window/reconnect.png)、[超时](window/timeout.png)、[校验](window/error.png)、[键盘](window/desk001.png)、[鼠标](window/mouse.png)、[输入关闭](window/off.png)、[低清](window/raw.png)、[结算](window/loss204.png)。这些是实际 WinForms 绘制函数的离线回放，串口速率为示例。','',
'|类别|状态|R5 原生|R5 增强差异|R6 原生|R6 原始差异|R6 增强差异|','|---|---|---|---:|---|---:|---:|']
for r in after:
    n=r['id']
    lines.append('|%s|%s|[基线](before/%s.native.png)|[%d](before/%s.ui.png)|[原生](after/%s.native.png)|[%d](after/%s.png)|[%d](after/%s.ui.png)|'%(r['group'],n,n,r['old'],n,n,r['raw_diff'],n,r['ui_diff'],n))
(d/'全页面可读性矩阵.md').write_text('\n'.join(lines).replace('191 个常规或边界输入外加故障样本','常规、边界输入和故障样本'),'utf8')
