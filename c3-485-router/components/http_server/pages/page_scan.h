/* WiFi Scan page templates */
#include "router_config.h"

#if !CONFIG_ETH_UPLINK
/* WiFi Scan Page */
#define SCAN_PAGE "<html>\
<head>\
<meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=0'>\
<meta charset='UTF-8'>\
<meta http-equiv='refresh' content='%d'>\
<title>WiFi 扫描</title>\
<link rel='icon' href='favicon.png'>\
</head>\
<style>\
* { box-sizing: border-box; margin: 0; padding: 0; }\
body {\
font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif;\
background: var(--bg);\
color: var(--fg); padding: 1rem; min-height: 100vh; line-height: 1.6;\
}\
h1 { font-size: 1.5rem; font-weight: 600; color: var(--accent); margin-bottom: 1rem; text-shadow: 0 0 20px rgba(var(--accent-rgb), 0.3); }\
#container { max-width: 700px; margin: 0 auto; padding: 1.5rem; background: var(--card); border-radius: 16px; box-shadow: 0 8px 32px var(--shadow); }\
.data-table { width: 100%%; border-collapse: collapse; margin: 1rem 0; background: var(--panel); border-radius: 12px; overflow: hidden; border: 1px solid rgba(var(--accent-rgb), 0.15); }\
.data-table thead { background: rgba(var(--accent-rgb), 0.15); }\
.data-table th { padding: 0.75rem 0.5rem; text-align: left; font-weight: 600; color: var(--accent); font-size: 0.9rem; }\
.data-table td { padding: 0.75rem 0.5rem; border-bottom: 1px solid var(--line); font-size: 0.9rem; }\
.data-table tbody tr:last-child td { border-bottom: none; }\
.data-table tbody tr:hover { background: rgba(var(--accent-rgb), 0.08); }\
.signal-bars { display: inline-flex; align-items: flex-end; gap: 2px; height: 16px; vertical-align: middle; }\
.signal-bars .bar { width: 4px; border-radius: 1px; background: var(--muted2); }\
.signal-bars .bar.active.signal-excellent { background: #4caf50; }\
.signal-bars .bar.active.signal-good { background: #8bc34a; }\
.signal-bars .bar.active.signal-fair { background: #ffc107; }\
.signal-bars .bar.active.signal-weak { background: #ff9800; }\
.signal-bars .bar.active.signal-poor { background: #f44336; }\
.connect-button { background: linear-gradient(135deg, #667eea 0%%, #764ba2 100%%); color: #fff; border: none; border-radius: 6px; padding: 0.4rem 0.8rem; font-size: 0.8rem; font-weight: 600; cursor: pointer; text-decoration: none; display: inline-block; }\
.connect-button:hover { transform: translateY(-1px); box-shadow: 0 4px 12px rgba(102, 126, 234, 0.4); }\
.refresh-note { color: var(--muted); font-size: 0.8rem; margin-bottom: 1rem; }\
@keyframes pulse { 0%%, 100%% { opacity: 1; } 50%% { opacity: 0.5; } }\
@media (max-width: 600px) { body { padding: 0.5rem; } #container { padding: 1rem; } .data-table th, .data-table td { padding: 0.5rem 0.25rem; font-size: 0.8rem; } }\
/* ---- theme: light default, body.theme-dark = night ---- */ body { --bg: linear-gradient(135deg, #eaf0f6, #d9e4ee); --fg: #1f2937; --accent: #0077cc; --accent-rgb: 0,119,204; --panel: rgba(255,255,255,0.85); --panel-40: rgba(255,255,255,0.7); --panel-strong: rgba(255,255,255,0.95); --card: rgba(255,255,255,0.92); --card-strong: rgba(255,255,255,0.98); --option-bg: #ffffff; --input-bg: rgba(0,0,0,0.05); --shadow: rgba(31,45,61,0.18); --line: rgba(31,45,61,0.08); --muted: #6b7280; --muted2: #556172; } body.theme-dark { --bg: linear-gradient(135deg, #1a1a2e, #16213e); --fg: #e0e0e0; --accent: #00d9ff; --accent-rgb: 0,217,255; --panel: rgba(22,33,62,0.6); --panel-40: rgba(22,33,62,0.4); --panel-strong: rgba(22,33,62,0.8); --card: rgba(30,30,46,0.9); --card-strong: rgba(30,30,46,0.98); --option-bg: #16213e; --input-bg: rgba(255,255,255,0.1); --shadow: rgba(0,0,0,0.4); --line: rgba(255,255,255,0.05); --muted: #888; --muted2: #666; } </style>\
<body>\
<div id='container'>\
<div style='display: flex; justify-content: space-between; align-items: center; margin-bottom: 0.5rem;'>\
<div style='display: flex; align-items: center;'>\
<a href='/' style='display: inline-block; margin-right: 1rem;'><img src='/favicon.png' alt='Home' style='width: 64px; height: 64px; border: none;'></a>\
<h1 style='margin: 0;'>WiFi 扫描</h1>\
</div>\
</div>\
<p class='refresh-note'>每 15 秒自动刷新。共发现 %d 个网络。</p>\
<table class='data-table'>\
<thead>\
<tr>\
<th>SSID</th>\
<th>信号</th>\
<th>信道</th>\
<th>加密方式</th>\
%s\
</tr>\
</thead>\
<tbody>\
%s\
</tbody>\
</table>\
<div style='margin-top: 2rem; text-align: center;'>\
<a href='/' style='padding: 0.75rem 2rem; background: linear-gradient(135deg, #667eea 0%%, #764ba2 100%%); color: #fff; border: none; border-radius: 8px; text-decoration: none; font-size: 0.95rem; font-weight: 600;'>🏠 主页</a>\
</div>\
</div>\
<button id='themeBtn' onclick='toggleTheme()' title='切换白天/夜间模式' style='position: fixed; top: 12px; right: 12px; z-index: 999; width: 42px; height: 42px; border-radius: 999px; border: 1px solid rgba(var(--accent-rgb), 0.35); background: var(--card); font-size: 1.25rem; cursor: pointer; padding: 0;'>🌙</button><script>(function(){var btn=document.getElementById('themeBtn');function set(t){document.body.classList.toggle('theme-dark',t==='dark');btn.textContent=(t==='dark'?'☀️':'🌙');try{localStorage.setItem('routerTheme',t);}catch(e){}}window.toggleTheme=function(){set(document.body.classList.contains('theme-dark')?'light':'dark');};var t='light';try{t=localStorage.getItem('routerTheme')||'light';}catch(e){}if(t==='dark')set('dark');})();</script></body>\
</html>\
"
#endif /* !CONFIG_ETH_UPLINK */
