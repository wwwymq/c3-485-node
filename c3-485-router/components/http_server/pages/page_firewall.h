/* Firewall page templates */
/* Firewall (ACL) Page */
/* Firewall Page - Chunked for streaming */
#define FIREWALL_CHUNK_HEAD "<html>\
<head>\
<meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=0'>\
<meta charset='UTF-8'>\
<title>防火墙</title>\
<link rel='icon' href='favicon.png'>\
</head>\
<style>\
* { box-sizing: border-box; margin: 0; padding: 0; }\
body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif; background: var(--bg); color: var(--fg); padding: 1rem; min-height: 100vh; line-height: 1.6; }\
h1 { font-size: 1.5rem; font-weight: 600; color: var(--accent); margin-bottom: 1rem; text-shadow: 0 0 20px rgba(var(--accent-rgb), 0.3); }\
h2 { font-size: 1.1rem; font-weight: 500; color: var(--accent); margin: 1.2rem 0 0.5rem 0; padding-bottom: 0.3rem; border-bottom: 1px solid rgba(var(--accent-rgb), 0.2); }\
h3 { font-size: 0.95rem; font-weight: 500; color: #f093fb; margin: 0.8rem 0 0.3rem 0; }\
#container { max-width: 900px; margin: 0 auto; padding: 1.5rem; background: var(--card); border-radius: 16px; box-shadow: 0 8px 32px var(--shadow); }\
.data-table { width: 100%; border-collapse: collapse; margin: 0.5rem 0; background: var(--panel); border-radius: 8px; overflow: hidden; border: 1px solid rgba(var(--accent-rgb), 0.15); font-size: 0.8rem; }\
.data-table thead { background: rgba(var(--accent-rgb), 0.15); }\
.data-table th { padding: 0.4rem 0.2rem; text-align: left; font-weight: 600; color: var(--accent); font-size: 0.75rem; }\
.data-table td { padding: 0.4rem 0.2rem; border-bottom: 1px solid var(--line); font-size: 0.75rem; }\
.data-table tbody tr:last-child td { border-bottom: none; }\
.data-table tbody tr:hover { background: rgba(var(--accent-rgb), 0.08); }\
table.form-table { width: 100%; border-collapse: collapse; }\
table.form-table td { padding: 0.3rem 0; vertical-align: top; }\
table.form-table td:first-child { color: var(--muted); font-size: 0.8rem; padding-right: 0.5rem; width: 22%; text-align: right; }\
input[type='text'], input[type='number'], select { width: 100%; background: var(--panel); border: 1px solid rgba(var(--accent-rgb), 0.2); border-radius: 6px; color: var(--fg); padding: 0.4rem; font-size: 0.85rem; }\
input:focus, select:focus { outline: none; border-color: var(--accent); }\
.ok-button { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; border: none; border-radius: 6px; padding: 0.5rem 1rem; font-size: 0.85rem; font-weight: 600; cursor: pointer; width: 100%; margin-top: 0.25rem; }\
.red-button { background: linear-gradient(135deg, #f093fb 0%, #f5576c 100%); color: #fff; border: none; border-radius: 4px; padding: 0.2rem 0.4rem; font-size: 0.7rem; font-weight: 600; cursor: pointer; text-decoration: none; display: inline-block; }\
.orange-button { background: linear-gradient(135deg, #ff9a56 0%, #ff6b35 100%); color: #fff; border: none; border-radius: 4px; padding: 0.2rem 0.4rem; font-size: 0.7rem; font-weight: 600; cursor: pointer; text-decoration: none; display: inline-block; }\
.acl-section { margin-bottom: 1rem; padding: 0.8rem; background: var(--panel-40); border-radius: 10px; border: 1px solid rgba(var(--accent-rgb), 0.15); }\
.stats { font-size: 0.75rem; color: var(--muted); margin-bottom: 0.3rem; }\
.stats span { margin-right: 0.8rem; }\
.stats .allowed { color: #4caf50; }\
.stats .denied { color: #f44336; }\
@media (max-width: 768px) { body { padding: 0.5rem; } #container { padding: 1rem; } .data-table { font-size: 0.65rem; display: block; overflow-x: auto; } .data-table th, .data-table td { padding: 0.2rem 0.1rem; font-size: 0.65rem; } }\
.modal-overlay { display: none; position: fixed; top: 0; left: 0; width: 100%; height: 100%; background: rgba(0,0,0,0.7); z-index: 1000; justify-content: center; align-items: center; }\
.modal-overlay.show { display: flex; }\
.modal-box { background: var(--card-strong); border: 2px solid #f5576c; border-radius: 12px; padding: 1.5rem; max-width: 400px; text-align: center; box-shadow: 0 8px 32px rgba(245, 87, 108, 0.3); }\
.modal-box h3 { color: #f5576c; margin-bottom: 1rem; }\
.modal-box p { color: var(--fg); margin-bottom: 1.5rem; }\
.modal-box button { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; border: none; border-radius: 6px; padding: 0.5rem 1.5rem; font-size: 0.9rem; font-weight: 600; cursor: pointer; }\
/* ---- theme: light default, body.theme-dark = night ---- */ body { --bg: linear-gradient(135deg, #eaf0f6, #d9e4ee); --fg: #1f2937; --accent: #0077cc; --accent-rgb: 0,119,204; --panel: rgba(255,255,255,0.85); --panel-40: rgba(255,255,255,0.7); --panel-strong: rgba(255,255,255,0.95); --card: rgba(255,255,255,0.92); --card-strong: rgba(255,255,255,0.98); --option-bg: #ffffff; --input-bg: rgba(0,0,0,0.05); --shadow: rgba(31,45,61,0.18); --line: rgba(31,45,61,0.08); --muted: #6b7280; --muted2: #556172; } body.theme-dark { --bg: linear-gradient(135deg, #1a1a2e, #16213e); --fg: #e0e0e0; --accent: #00d9ff; --accent-rgb: 0,217,255; --panel: rgba(22,33,62,0.6); --panel-40: rgba(22,33,62,0.4); --panel-strong: rgba(22,33,62,0.8); --card: rgba(30,30,46,0.9); --card-strong: rgba(30,30,46,0.98); --option-bg: #16213e; --input-bg: rgba(255,255,255,0.1); --shadow: rgba(0,0,0,0.4); --line: rgba(255,255,255,0.05); --muted: #888; --muted2: #666; } </style>\
<body>"

/* After error modal, before logout section */
#define FIREWALL_CHUNK_MID1 "\
<div id='container'>\
<div style='display: flex; justify-content: space-between; align-items: center; margin-bottom: 0.5rem;'>\
<div style='display: flex; align-items: center;'>\
<a href='/' style='display: inline-block; margin-right: 1rem;'><img src='/favicon.png' alt='Home' style='width: 64px; height: 64px; border: none;'></a>\
<h1 style='margin: 0;'>防火墙</h1>\
</div>"

/* After logout section, before ACL sections */
#define FIREWALL_CHUNK_MID2 "\
</div>\
<p style='color: var(--muted); font-size: 0.8rem; margin-bottom: 0.8rem;'>规则自上而下匹配，命中即生效。无匹配 = 放行（默认宽松）。</p>"

/* After ACL sections (add form and footer) */
#define FIREWALL_CHUNK_TAIL "\
<h2>添加防火墙规则</h2>\
<form action='/firewall' method='GET'>\
<table class='form-table'>\
<tr><td>方向</td><td><select name='acl_list'>\
<option value='0'>互联网 → 路由器（to_esp）</option>\
<option value='1'>路由器 → 互联网（from_esp）</option>\
<option value='2'>终端 → 路由器（to_ap）</option>\
<option value='3'>路由器 → 终端（from_ap）</option>\
</select></td></tr>\
<tr><td>协议</td><td><select name='proto'>\
<option value='0'>IP（任意）</option>\
<option value='6'>TCP</option>\
<option value='17'>UDP</option>\
<option value='1'>ICMP</option>\
</select></td></tr>\
<tr><td>源 IP</td><td><input type='text' name='src_ip' placeholder='任意、IP/CIDR 或设备名称'/></td></tr>\
<tr><td>源端口</td><td><input type='text' name='src_port' placeholder='* or port (TCP/UDP)'/></td></tr>\
<tr><td>目标 IP</td><td><input type='text' name='dst_ip' placeholder='任意、IP/CIDR 或设备名称'/></td></tr>\
<tr><td>目标端口</td><td><input type='text' name='dst_port' placeholder='* or port (TCP/UDP)'/></td></tr>\
<tr><td>操作</td><td><select name='action'>\
<option value='1'>放行</option>\
<option value='0'>拒绝</option>\
<option value='3'>放行+监控</option>\
<option value='2'>拒绝+监控</option>\
</select></td></tr>\
<tr><td></td><td><input type='submit' name='acl_action' value='添加规则' class='ok-button'/></td></tr>\
</table>\
</form>\
<div style='margin-top: 1.5rem; text-align: center;'>\
<a href='/' style='padding: 0.6rem 1.5rem; background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; border: none; border-radius: 8px; text-decoration: none; font-size: 0.9rem; font-weight: 600;'>🏠 主页</a>\
</div>\
</div>\
<button id='themeBtn' onclick='toggleTheme()' title='切换白天/夜间模式' style='position: fixed; top: 12px; right: 12px; z-index: 999; width: 42px; height: 42px; border-radius: 999px; border: 1px solid rgba(var(--accent-rgb), 0.35); background: var(--card); font-size: 1.25rem; cursor: pointer; padding: 0;'>🌙</button><script>(function(){var btn=document.getElementById('themeBtn');function set(t){document.body.classList.toggle('theme-dark',t==='dark');btn.textContent=(t==='dark'?'☀️':'🌙');try{localStorage.setItem('routerTheme',t);}catch(e){}}window.toggleTheme=function(){set(document.body.classList.contains('theme-dark')?'light':'dark');};var t='light';try{t=localStorage.getItem('routerTheme')||'light';}catch(e){}if(t==='dark')set('dark');})();</script></body>\
</html>"

