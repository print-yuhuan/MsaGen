#pragma once

// 所有样式随程序编译，HTML 离线可读，打印时沿用相同的标题、表格和矢量图。
namespace msa::detail {
inline constexpr auto comparison_page = R"html(<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<meta name="color-scheme" content="light">
<title>交叉量具 R&amp;R 方法对比报告 · MsaGen</title>
<style>
:root{--blue:#3159cf;--teal:#08796c;--ink:#132541;--muted:#51637b;--line:#dce4ef;
      --paper:#fff;--wash:#f3f7ff;--signal:#a93632;--r:12px;color-scheme:light}
*{box-sizing:border-box}
body{margin:0;background:#eff3f9;color:var(--ink);font:15px/1.55 "Segoe UI","Microsoft YaHei UI","Noto Sans CJK SC",sans-serif;
     font-variant-numeric:tabular-nums}
h1,h2,h3,p,figure,dl,dd{margin:0}
p,dd,.source,.wrap{overflow-wrap:anywhere}
a{color:inherit;text-decoration:none}
nav{position:sticky;top:0;z-index:2;background:#fff;border-bottom:1px solid var(--line)}
nav>div,.sheet{width:min(100% - 36px,1040px);margin:auto}
nav>div,.brand,.stamp,.sheethead,.pair,.ribbon,figcaption,.sheetfoot{display:flex;align-items:center;gap:12px}
nav>div{min-height:64px;justify-content:flex-end;gap:4px;overflow-x:auto}nav a{white-space:nowrap}
nav a{padding:9px 15px;border-radius:8px;font-weight:600;font-size:14px;color:var(--muted)}
nav a:hover,nav a:focus-visible{background:var(--wash);color:var(--blue)}
nav a:focus-visible{outline:2px solid var(--blue)}
.brand{margin-right:auto;font-size:20px;font-weight:650;gap:9px}
.brand svg{width:32px;height:32px}
main{padding:24px 0 1px}
.sheet{padding:36px 42px 22px;background:var(--paper);border:1px solid var(--line);border-radius:16px;
       box-shadow:0 5px 24px #21375a08;margin-bottom:24px;scroll-margin-top:80px}
.stamp,.sheethead,.sheetfoot,figcaption{justify-content:space-between}
.stamp,.chapter{font-size:13px;color:var(--blue);font-weight:650;letter-spacing:.05em}
.stamp{margin-bottom:10px}
.tag,.count{display:inline-block;font-size:13px;letter-spacing:0;color:var(--teal);
            padding:4px 11px;border-radius:6px;background:#e6f6f1;white-space:nowrap;font-weight:600}
.sim{background:#fff4df;color:#865000}
.count{background:#edf3ff;color:#274daf}
h1,h2,h3{font-weight:650;line-height:1.35;letter-spacing:.005em}
h1{font-size:30px}
h2{font-size:24px}
h3{font-size:17px}
.chapter{display:inline-block;margin-bottom:6px}
.sheethead{padding-bottom:16px;border-bottom:1px solid var(--line);margin-bottom:18px}
.sheethead>div{min-width:0}
.source,.sub,.note,figcaption,.sheetfoot,.pair small{color:var(--muted)}
.source,.sub{margin-top:8px;font-size:14px}
.note,figcaption,.sheetfoot{font-size:13px}
.note{margin-top:10px}
.sheetfoot{border-top:1px solid var(--line);padding-top:14px;margin-top:24px}
.sheetfoot a{color:var(--blue)}
.facts,.cards,.split{display:grid;gap:14px}
.facts{grid-template-columns:repeat(4,minmax(0,1fr));margin-top:18px;
       padding:14px 18px;background:#f4f7fc;border-radius:var(--r);gap:12px 20px}
.facts div{min-width:0}
dt,.eyebrow{font-size:13px;line-height:1.45;color:var(--muted)}
dd{font-weight:600;margin-top:3px}
.cards{grid-template-columns:repeat(3,minmax(0,1fr));margin-top:20px}
.card,.box,figure{border:1px solid var(--line);border-radius:var(--r);min-width:0}
.card,.box{padding:16px 18px}
.card h3{margin-bottom:12px}
.pair{justify-content:space-between;gap:5px;line-height:1.3;margin:8px 0 5px}
.pair b{font-size:20px;letter-spacing:-.015em;overflow-wrap:anywhere}
.pair small{font-size:13px}
.track{height:5px;border-radius:3px;background:#edf1f7;overflow:hidden}
.track i{display:block;height:100%;border-radius:inherit;background:currentColor}
.x{color:var(--blue)}
.a{color:var(--teal)}
.diff{display:flex;align-items:baseline;justify-content:space-between;gap:4px;
      margin-top:14px;padding-top:10px;border-top:1px solid var(--line);font-size:14px}
.diff b{overflow-wrap:anywhere;text-align:right}
.ribbon{margin:22px 0 10px}
.ribbon:before{content:"";display:block;width:4px;height:17px;border-radius:2px;background:var(--blue)}
.tablebox{overflow:auto;border:1px solid var(--line);border-radius:10px}
table{border-spacing:0;width:100%;font-size:14px;white-space:nowrap}
th,td{padding:9px 14px;text-align:right}
th:first-child{text-align:left}
thead{background:#edf3fc;color:#334762}
thead th{font-weight:600}
tbody th{font-weight:500}
tr+tr>*{border-top:1px solid #e7edf5}
tr.group>*{border-top:2px solid #ccd9eb}
tr.key{background:#f7faff}
tr.key th{font-weight:650}
tbody tr:hover{background:#eff5ff}
td.delta{color:#435970}
.dot{display:inline-block;width:9px;height:9px;background:currentColor;border-radius:50%;margin-right:6px}
.split{grid-template-columns:repeat(2,minmax(0,1fr));margin-top:16px}
.box{background:#f8fafd}
.box p{font-size:14px;margin-top:6px}
.box strong{color:var(--blue)}
.callout{padding:14px 18px;border-left:3px solid var(--blue);background:var(--wash);
         border-radius:0 8px 8px 0;margin:14px 0}
.callout strong{color:#2249b6}
.callout p{font-size:14px;margin-top:4px}
figure{padding:12px 14px;margin-top:16px;break-inside:avoid}
.plot{overflow-x:auto}
.plot svg{width:100%;height:auto;display:block;min-width:580px}
.reading:hover{fill:#3159cf;fill-opacity:.12;cursor:crosshair}
.point,.groups td{scroll-margin-block:200px}
.point:hover,.point:target,.plot a:focus-visible .point{stroke:#132541;stroke-width:2.2;cursor:pointer}
.point:target{fill:#3159cf;fill-opacity:.10}
.groups td a{display:block;text-decoration:underline;text-decoration-color:#91a8db;text-underline-offset:3px}
.groups td:target,.groups td:focus-within{outline:2px solid var(--blue);outline-offset:-2px;background:#edf3ff}
.groups td a:hover{color:var(--blue)}
details{margin-top:12px}
summary{padding:8px 0;color:var(--blue);font-weight:600;cursor:pointer}
figcaption{text-align:left;border-top:1px solid var(--line);padding:11px 4px 0;margin-top:6px}
.hot{color:var(--signal);background:#fff2ee;font-weight:650}
.groups th:not(:first-child),.groups thead tr+tr th{text-align:center}
.groups td{text-align:center}
.groups td:nth-child(even),.groups thead tr+tr th:nth-child(odd){border-left:1px solid var(--line)}
.groups .operator{white-space:normal;overflow-wrap:anywhere;max-width:240px;min-width:132px}
@media screen and (max-width:860px){
 .sheet{padding:22px 20px 16px}
 .card,.box{padding:13px}
 th,td{padding:8px 10px}
 .pair b{font-size:17px}
 .facts{grid-template-columns:repeat(2,minmax(0,1fr))}
}
@media screen and (max-width:680px){
 nav>div,.sheet{width:calc(100% - 20px)}
 nav>div{justify-content:space-between;min-height:50px;gap:0}
 nav a{padding:7px 5px;font-size:13px}
 .brand{display:none}
 main{padding-top:10px}
 .sheet{padding:18px 14px 14px;margin-bottom:12px;scroll-margin-top:58px}
 .cards,.split{grid-template-columns:1fr;gap:9px}
 h1{font-size:23px}h2{font-size:20px}
 .pair b{font-size:19px}
 .facts{padding:12px;gap:10px}
 .card{padding:14px}
 .sheethead,figcaption{align-items:start;flex-direction:column;gap:8px}
 .sheetfoot{flex-wrap:wrap;gap:4px}
 figure{padding:6px}
}
@page{size:A4;margin:12mm 12mm 13mm}
@media print{
 *{print-color-adjust:exact;-webkit-print-color-adjust:exact}
 body{background:white;font-size:10pt;line-height:1.42}
 nav,.sheetfoot a,.screen-only{display:none}
 .groups td a{text-decoration:none}
 .groups td:target,.groups td:focus-within{outline:none;background:inherit}
 main,.sheet{margin:0;padding:0;width:100%;max-width:none;border:none;border-radius:0;box-shadow:none}
 .sheet+.sheet{break-before:page}
 .sheethead{padding-bottom:9px;margin-bottom:10px}
 .sheetfoot{margin-top:12px;padding-top:8px}
 .sheethead,.stamp,.ribbon,h1,h2,h3,thead,thead+tbody tr:first-child th{break-after:avoid}
 thead{display:table-header-group}
 .sheetfoot,figcaption,.note{break-before:avoid}
 .cards,.card,.box,.callout,tr,.facts{break-inside:avoid}
 .chapter,.note,.eyebrow,dt,figcaption,.sheetfoot,.pair small,.tag,.count,.stamp{font-size:8.5pt}
 .source,.sub,.box p,.callout p,.diff{font-size:9pt}
 h1{font-size:21pt}h2{font-size:16pt}h3{font-size:11pt}
 .ribbon{margin:13px 0 7px}
 .cards,.facts,.split{margin-top:12px;gap:9px}
 .facts,.card,.box,.callout{padding:9px 11px}
 .callout{margin:10px 0}
 .card h3,.stamp{margin-bottom:6px}
 .pair{margin:5px 0 3px}
 .pair b{font-size:12pt}
 .diff{margin-top:8px;padding-top:6px}
 .track{height:4px}
 .tablebox,.plot{overflow:visible}
 table{font-size:9pt;table-layout:fixed;white-space:normal;overflow-wrap:anywhere}
 th,td{padding:5px 7px}
 .anova th:first-child{width:17%}
 .anova th:nth-child(2){width:7%}
 .anova th:last-child{width:25%}
 .anova td:last-child{white-space:nowrap}
 .groups .operator{min-width:0}
 .groups th,.groups td{padding:5px 2px;font-size:8.5pt}
 figure{margin-top:12px;padding:6px 9px}
 .plot svg{min-width:0}
 figcaption{padding:7px 2px 0;gap:8px;margin-top:3px}
 .reading{display:none}
}
</style></head>
<body>
)html";
} // namespace msa::detail
