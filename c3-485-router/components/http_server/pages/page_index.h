/* Index page templates */
#include "router_config.h"

#if CONFIG_ETH_UPLINK
#define INDEX_TITLE "ESP32 NAT Router (LAN)"
#else
#define INDEX_TITLE "ESP32 NAT Router"
#endif

/* Index Page - Chunked for streaming */
#define INDEX_CHUNK_HEAD "<html>\
<head>\
<meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=0'>\
<meta charset='UTF-8'>\
<title>" INDEX_TITLE "</title>\
<link rel='icon' href='favicon.png'>\
</head>\
<style>\
* {\
box-sizing: border-box;\
margin: 0;\
padding: 0;\
}\
\
body {\
font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif;\
background: var(--bg);\
color: var(--fg);\
padding: 1rem;\
min-height: 100vh;\
line-height: 1.6;\
}\
\
h1 {\
font-size: 1.75rem;\
font-weight: 600;\
color: var(--accent);\
margin-bottom: 0.5rem;\
text-align: center;\
text-shadow: 0 0 20px rgba(var(--accent-rgb), 0.3);\
}\
\
h2 {\
font-size: 1.25rem;\
font-weight: 500;\
color: var(--accent);\
margin: 1.5rem 0 1rem 0;\
}\
\
#container {\
max-width: 600px;\
margin: 0 auto;\
padding: 1.5rem;\
background: var(--card);\
border-radius: 16px;\
box-shadow: 0 8px 32px var(--shadow);\
backdrop-filter: blur(10px);\
}\
\
.status-table {\
background: var(--panel);\
border-radius: 12px;\
padding: 1rem;\
margin: 1rem 0;\
border: 1px solid rgba(var(--accent-rgb), 0.15);\
}\
\
.status-table table {\
width: 100%;\
border-collapse: collapse;\
}\
\
.status-table td {\
padding: 0.75rem 0.5rem;\
font-size: 0.95rem;\
border-bottom: 1px solid var(--line);\
}\
\
.status-table tr:last-child td {\
border-bottom: none;\
}\
\
.status-table td:first-child {\
color: var(--muted);\
text-align: right;\
padding-right: 1rem;\
width: 45%;\
font-size: 0.9rem;\
}\
\
.status-table td:last-child {\
color: var(--fg);\
font-weight: 500;\
}\
\
.button-container {\
display: grid;\
grid-template-columns: 1fr 1fr;\
gap: 1rem;\
margin: 2rem 0 1rem 0;\
}\
\
.nav-button {\
background: linear-gradient(135deg, #667eea 0%, #764ba2 100%);\
color: #fff;\
border: none;\
border-radius: 12px;\
padding: 1.25rem 1rem;\
font-size: 1rem;\
font-weight: 600;\
text-decoration: none;\
display: flex;\
align-items: center;\
justify-content: center;\
cursor: pointer;\
transition: all 0.3s ease;\
box-shadow: 0 4px 15px rgba(102, 126, 234, 0.4);\
text-align: center;\
}\
\
.nav-button:hover {\
transform: translateY(-2px);\
box-shadow: 0 6px 20px rgba(102, 126, 234, 0.6);\
}\
\
.nav-button:active {\
transform: translateY(0);\
}\
\
@media (max-width: 600px) {\
body {\
padding: 0.5rem;\
}\
\
#container {\
padding: 1rem;\
border-radius: 12px;\
}\
\
h1 {\
font-size: 1.5rem;\
}\
\
h2 {\
font-size: 1.1rem;\
}\
\
.button-container {\
grid-template-columns: 1fr;\
gap: 0.75rem;\
}\
\
.status-table td {\
padding: 0.5rem 0.25rem;\
font-size: 0.85rem;\
}\
\
.status-table td:first-child {\
width: 50%;\
font-size: 0.8rem;\
}\
}\
/* ---- theme: light default, body.theme-dark = night ---- */ body { --bg: linear-gradient(135deg, #eaf0f6, #d9e4ee); --fg: #1f2937; --accent: #0077cc; --accent-rgb: 0,119,204; --panel: rgba(255,255,255,0.85); --panel-40: rgba(255,255,255,0.7); --panel-strong: rgba(255,255,255,0.95); --card: rgba(255,255,255,0.92); --card-strong: rgba(255,255,255,0.98); --option-bg: #ffffff; --input-bg: rgba(0,0,0,0.05); --shadow: rgba(31,45,61,0.18); --line: rgba(31,45,61,0.08); --muted: #6b7280; --muted2: #556172; } body.theme-dark { --bg: linear-gradient(135deg, #1a1a2e, #16213e); --fg: #e0e0e0; --accent: #00d9ff; --accent-rgb: 0,217,255; --panel: rgba(22,33,62,0.6); --panel-40: rgba(22,33,62,0.4); --panel-strong: rgba(22,33,62,0.8); --card: rgba(30,30,46,0.9); --card-strong: rgba(30,30,46,0.98); --option-bg: #16213e; --input-bg: rgba(255,255,255,0.1); --shadow: rgba(0,0,0,0.4); --line: rgba(255,255,255,0.05); --muted: #888; --muted2: #666; } </style>\
<body>\
<div id='container'>\
<div style='display: flex; justify-content: space-between; align-items: center; margin-bottom: 0.5rem;'>\
<div style='display: flex; align-items: center;'>\
<a href='/' style='display: inline-block; margin-right: 1rem;'><img src='/favicon.png' alt='Home' style='width: 64px; height: 64px; border: none;'></a>\
<h1 style='margin: 0;'>" INDEX_TITLE "</h1>\
</div>"
/* Logout button streamed here */

#define INDEX_CHUNK_STATUS_OPEN "\
</div>\
<h2>系统状态</h2>\
<div class='status-table'>\
<table>"
/* Status rows streamed here */

#define INDEX_CHUNK_STATUS_CLOSE "\
</table>\
</div>"

#if !CONFIG_ETH_UPLINK
#define INDEX_CHUNK_BUTTONS "\
<div class='button-container'>\
<a href='/setup' class='nav-button'>🚀 快速设置</a>\
<a href='/scan' class='nav-button'>📡 WiFi 扫描</a>\
<a href='/config' class='nav-button'>⚙️ 配置</a>\
<a href='/mappings' class='nav-button'>🔀 端口映射</a>\
<a href='/firewall' class='nav-button'>🛡️ 防火墙</a>\
<a href='/vpn' class='nav-button'>🔒 VPN</a>\
</div>"
#else
#define INDEX_CHUNK_BUTTONS "\
<div class='button-container'>\
<a href='/config' class='nav-button'>⚙️ 配置</a>\
<a href='/mappings' class='nav-button'>🔀 端口映射</a>\
<a href='/firewall' class='nav-button'>🛡️ 防火墙</a>\
<a href='/vpn' class='nav-button'>🔒 VPN</a>\
</div>"
#endif
/* Auth UI streamed here */

#define INDEX_CHUNK_TAIL "\
<div style='margin-top: 2rem; padding-top: 1rem; border-top: 1px solid var(--input-bg); text-align: center;'>\
<span style='color: var(--muted2); font-size: 0.75rem; font-family: monospace;'>v%s | Build: %s %s | ESP-IDF: "\
IDF_VER\
" | <a href='https://github.com/martin-ger/esp32_nat_router' target='_blank' rel='noopener' style='color: var(--accent); text-decoration: none;'>源地址</a></span>\
</div>\
</div>\
<button id='themeBtn' onclick='toggleTheme()' title='切换白天/夜间模式' style='position: fixed; top: 12px; right: 12px; z-index: 999; width: 42px; height: 42px; border-radius: 999px; border: 1px solid rgba(var(--accent-rgb), 0.35); background: var(--card); font-size: 1.25rem; cursor: pointer; padding: 0;'>🌙</button><script>(function(){var btn=document.getElementById('themeBtn');function set(t){document.body.classList.toggle('theme-dark',t==='dark');btn.textContent=(t==='dark'?'☀️':'🌙');try{localStorage.setItem('routerTheme',t);}catch(e){}}window.toggleTheme=function(){set(document.body.classList.contains('theme-dark')?'light':'dark');};var t='light';try{t=localStorage.getItem('routerTheme')||'light';}catch(e){}if(t==='dark')set('dark');})();</script></body>\
</html>"

