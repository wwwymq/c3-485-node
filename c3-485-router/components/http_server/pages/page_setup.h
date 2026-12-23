/* Getting Started page templates */
#include "router_config.h"

#if !CONFIG_ETH_UPLINK
/* Getting Started Page */
#define SETUP_CHUNK_HEAD "<html>\
<head>\
<meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=0'>\
<meta charset='UTF-8'>\
<title>快速设置</title>\
<link rel='icon' href='favicon.png'>\
</head>\
<style>\
* { box-sizing: border-box; margin: 0; padding: 0; }\
body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif; background: var(--bg); color: var(--fg); padding: 1rem; min-height: 100vh; line-height: 1.6; }\
h1 { font-size: 1.5rem; font-weight: 600; color: var(--accent); margin-bottom: 1rem; text-shadow: 0 0 20px rgba(var(--accent-rgb), 0.3); }\
h2 { font-size: 1.15rem; font-weight: 500; color: var(--accent); margin: 1.5rem 0 0.75rem 0; padding-bottom: 0.5rem; border-bottom: 1px solid rgba(var(--accent-rgb), 0.2); }\
#container { max-width: 500px; margin: 0 auto; padding: 1.5rem; background: var(--card); border-radius: 16px; box-shadow: 0 8px 32px var(--shadow); backdrop-filter: blur(10px); }\
table { width: 100%; border-collapse: collapse; }\
td { padding: 0.5rem 0; vertical-align: top; }\
td:first-child { color: var(--muted); font-size: 0.9rem; padding-right: 0.75rem; width: 35%; text-align: right; }\
input[type='text'], input[type='password'] { width: 100%; background: var(--panel); border: 1px solid rgba(var(--accent-rgb), 0.2); border-radius: 8px; color: var(--fg); padding: 0.75rem; font-size: 0.95rem; }\
input[type='text']:focus, input[type='password']:focus { outline: none; border-color: var(--accent); box-shadow: 0 0 0 3px rgba(var(--accent-rgb), 0.15); background: var(--panel-strong); }\
input::placeholder { color: var(--muted2); }\
input[type='checkbox'] { -webkit-appearance: none; -moz-appearance: none; appearance: none; width: 18px; height: 18px; border: 2px solid rgba(var(--accent-rgb), 0.3); border-radius: 4px; background: var(--panel); cursor: pointer; vertical-align: middle; position: relative; flex-shrink: 0; }\
input[type='checkbox']:checked { background: var(--accent); border-color: var(--accent); }\
input[type='checkbox']:checked::after { content: ''; position: absolute; left: 4px; top: 1px; width: 6px; height: 10px; border: solid #fff; border-width: 0 2px 2px 0; transform: rotate(45deg); }\
input[type='checkbox']:focus { outline: none; border-color: var(--accent); box-shadow: 0 0 0 3px rgba(var(--accent-rgb), 0.15); }\
.ok-button { border: none; border-radius: 8px; padding: 0.75rem 1.5rem; font-size: 0.95rem; font-weight: 600; cursor: pointer; width: 100%; margin-top: 0.5rem; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; box-shadow: 0 4px 15px rgba(102, 126, 234, 0.4); }\
.nav-link { display: inline-block; padding: 0.6rem 1.5rem; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; border: none; border-radius: 8px; text-decoration: none; font-size: 0.9rem; font-weight: 600; margin-right: 0.5rem; }\
@media (max-width: 600px) { body { padding: 0.5rem; } #container { padding: 1rem; } h1 { font-size: 1.25rem; } h2 { font-size: 1rem; } td:first-child { font-size: 0.8rem; width: 40%; } input[type='text'], input[type='password'] { font-size: 0.9rem; padding: 0.65rem; } .ok-button { font-size: 0.9rem; padding: 0.65rem 1.25rem; } }\
/* ---- theme: light default, body.theme-dark = night ---- */ body { --bg: linear-gradient(135deg, #eaf0f6, #d9e4ee); --fg: #1f2937; --accent: #0077cc; --accent-rgb: 0,119,204; --panel: rgba(255,255,255,0.85); --panel-40: rgba(255,255,255,0.7); --panel-strong: rgba(255,255,255,0.95); --card: rgba(255,255,255,0.92); --card-strong: rgba(255,255,255,0.98); --option-bg: #ffffff; --input-bg: rgba(0,0,0,0.05); --shadow: rgba(31,45,61,0.18); --line: rgba(31,45,61,0.08); --muted: #6b7280; --muted2: #556172; } body.theme-dark { --bg: linear-gradient(135deg, #1a1a2e, #16213e); --fg: #e0e0e0; --accent: #00d9ff; --accent-rgb: 0,217,255; --panel: rgba(22,33,62,0.6); --panel-40: rgba(22,33,62,0.4); --panel-strong: rgba(22,33,62,0.8); --card: rgba(30,30,46,0.9); --card-strong: rgba(30,30,46,0.98); --option-bg: #16213e; --input-bg: rgba(255,255,255,0.1); --shadow: rgba(0,0,0,0.4); --line: rgba(255,255,255,0.05); --muted: #888; --muted2: #666; } </style>\
<body>\
<div id='container'>\
<div style='display: flex; align-items: center; margin-bottom: 0.5rem;'>\
<a href='/' style='display: inline-block; margin-right: 1rem;'><img src='/favicon.png' alt='Home' style='width: 64px; height: 64px; border: none;'></a>\
<h1 style='margin: 0;'>快速设置</h1>\
</div>\
<script>\
var qs = window.location.search.substr(1);\
if (qs.indexOf('ap_ssid=') !== -1 || (qs.indexOf('ssid=') !== -1 && qs.indexOf('password=') !== -1)) {\
document.getElementById('container').style.display = 'none';\
document.body.innerHTML ='<div id=\"container\"><h1>快速设置</h1><p style=\"text-align:center; margin: 2rem 0; color: var(--accent);\">设置已保存，正在重启…</p></div>';\
setTimeout(\"location.href = '/'\", 10000);\
}\
</script>"

/* Setup form - uses: safe_ap_ssid, safe_ssid, sta_open checked */
#define SETUP_CHUNK_FORM "\
<form action='/setup' method='GET'>\
<h2>热点（AP）</h2>\
<table>\
<tr><td>SSID</td><td><input type='text' name='ap_ssid' value='%s' placeholder='热点名称'/></td></tr>\
<tr><td>密码</td><td><input type='password' name='ap_password' placeholder='保持不变'/></td></tr>\
</table>\
<h2>上行（互联网）</h2>\
<table>\
<tr><td>SSID</td><td><input type='text' name='ssid' value='%s' placeholder='WiFi 名称'/></td></tr>\
<tr><td>密码</td><td><input type='password' id='sta_pw' name='password' placeholder='保持不变' oninput=\"document.getElementById('sta_op').checked=false;\"/></td></tr>\
<tr><td></td><td><input type='checkbox' id='sta_op' name='sta_open' value='1' %s onchange=\"if(this.checked)document.getElementById('sta_pw').value='';\"> <span style='color:var(--muted);font-size:0.85rem;'>开放网络（无密码）</span></td></tr>\
<tr><td></td><td><input type='submit' value='保存并重启' class='ok-button'/></td></tr>\
</table>\
</form>\
<div style='margin-top: 1.5rem; text-align: center;'>\
<a href='/scan' class='nav-link'>📡 WiFi 扫描</a>\
<a href='/' class='nav-link'>🏠 主页</a>\
</div>\
</div>\
<button id='themeBtn' onclick='toggleTheme()' title='切换白天/夜间模式' style='position: fixed; top: 12px; right: 12px; z-index: 999; width: 42px; height: 42px; border-radius: 999px; border: 1px solid rgba(var(--accent-rgb), 0.35); background: var(--card); font-size: 1.25rem; cursor: pointer; padding: 0;'>🌙</button><script>(function(){var btn=document.getElementById('themeBtn');function set(t){document.body.classList.toggle('theme-dark',t==='dark');btn.textContent=(t==='dark'?'☀️':'🌙');try{localStorage.setItem('routerTheme',t);}catch(e){}}window.toggleTheme=function(){set(document.body.classList.contains('theme-dark')?'light':'dark');};var t='light';try{t=localStorage.getItem('routerTheme')||'light';}catch(e){}if(t==='dark')set('dark');})();</script></body>\
</html>"
#endif /* !CONFIG_ETH_UPLINK */
