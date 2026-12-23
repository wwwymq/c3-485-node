/* Configuration page templates */
#include "router_config.h"
#include "wifi_config.h"

/* Configuration Page - WiFi settings and MAC addresses */
/* Config Page - Chunked for streaming */
#define CONFIG_CHUNK_HEAD "<html>\
<head>\
<meta name='viewport' content='width=device-width, initial-scale=1, maximum-scale=1, user-scalable=0'>\
<meta charset='UTF-8'>\
<title>配置</title>\
<link rel='icon' href='favicon.png'>\
</head>\
<style>\
* { box-sizing: border-box; margin: 0; padding: 0; }\
body { font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif; background: var(--bg); color: var(--fg); padding: 1rem; min-height: 100vh; line-height: 1.6; }\
h1 { font-size: 1.5rem; font-weight: 600; color: var(--accent); margin-bottom: 1rem; text-shadow: 0 0 20px rgba(var(--accent-rgb), 0.3); }\
h2 { font-size: 1.15rem; font-weight: 500; color: var(--accent); margin: 1.5rem 0 0.75rem 0; padding-bottom: 0.5rem; border-bottom: 1px solid rgba(var(--accent-rgb), 0.2); }\
#container { max-width: 500px; margin: 0 auto; padding: 1.5rem; background: var(--card); border-radius: 16px; box-shadow: 0 8px 32px var(--shadow); backdrop-filter: blur(10px); }\
form { margin-bottom: 1.5rem; }\
table { width: 100%; border-collapse: collapse; }\
td { padding: 0.5rem 0; vertical-align: top; }\
td:first-child { color: var(--muted); font-size: 0.9rem; padding-right: 0.75rem; width: 35%; text-align: right; }\
input[type='text'], input[type='password'], input[type='number'] { width: 100%; background: var(--panel); border: 1px solid rgba(var(--accent-rgb), 0.2); border-radius: 8px; color: var(--fg); padding: 0.75rem; font-size: 0.95rem; }\
input[type='text']:focus, input[type='password']:focus, input[type='number']:focus, select:focus { outline: none; border-color: var(--accent); box-shadow: 0 0 0 3px rgba(var(--accent-rgb), 0.15); background: var(--panel-strong); }\
input::placeholder { color: var(--muted2); }\
select { width: 100%; background: var(--panel); border: 1px solid rgba(var(--accent-rgb), 0.2); border-radius: 8px; color: var(--fg); padding: 0.75rem; font-size: 0.95rem; cursor: pointer; -webkit-appearance: none; -moz-appearance: none; appearance: none; background-image: url(\"data:image/svg+xml,%3Csvg xmlns='http://www.w3.org/2000/svg' width='12' height='8'%3E%3Cpath d='M1 1l5 5 5-5' stroke='%2300d9ff' stroke-width='1.5' fill='none'/%3E%3C/svg%3E\"); background-repeat: no-repeat; background-position: right 0.75rem center; padding-right: 2rem; }\
select option { background: var(--option-bg); color: var(--fg); }\
input[type='checkbox'], input[type='radio'] { -webkit-appearance: none; -moz-appearance: none; appearance: none; width: 18px; height: 18px; border: 2px solid rgba(var(--accent-rgb), 0.3); border-radius: 4px; background: var(--panel); cursor: pointer; vertical-align: middle; position: relative; flex-shrink: 0; }\
input[type='radio'] { border-radius: 50%; }\
input[type='checkbox']:checked, input[type='radio']:checked { background: var(--accent); border-color: var(--accent); }\
input[type='checkbox']:checked::after { content: ''; position: absolute; left: 4px; top: 1px; width: 6px; height: 10px; border: solid #fff; border-width: 0 2px 2px 0; transform: rotate(45deg); }\
input[type='radio']:checked::after { content: ''; position: absolute; left: 3px; top: 3px; width: 8px; height: 8px; border-radius: 50%; background: #fff; }\
input[type='checkbox']:focus, input[type='radio']:focus { outline: none; border-color: var(--accent); box-shadow: 0 0 0 3px rgba(var(--accent-rgb), 0.15); }\
.ok-button, .red-button { border: none; border-radius: 8px; padding: 0.75rem 1.5rem; font-size: 0.95rem; font-weight: 600; cursor: pointer; width: 100%; margin-top: 0.5rem; }\
.ok-button { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: #fff; box-shadow: 0 4px 15px rgba(102, 126, 234, 0.4); }\
.red-button { background: linear-gradient(135deg, #f093fb 0%, #f5576c 100%); color: #fff; box-shadow: 0 4px 15px rgba(245, 87, 108, 0.4); }\
small { display: block; color: var(--muted); font-size: 0.85rem; margin-top: 0.5rem; line-height: 1.4; }\
@media (max-width: 600px) { body { padding: 0.5rem; } #container { padding: 1rem; } h1 { font-size: 1.25rem; } h2 { font-size: 1rem; } td:first-child { font-size: 0.8rem; width: 40%; } input[type='text'], input[type='password'], input[type='number'], select { font-size: 0.9rem; padding: 0.65rem; } select { padding-right: 1.75rem; } .ok-button, .red-button { font-size: 0.9rem; padding: 0.65rem 1.25rem; } }\
/* ---- theme: light default, body.theme-dark = night ---- */ body { --bg: linear-gradient(135deg, #eaf0f6, #d9e4ee); --fg: #1f2937; --accent: #0077cc; --accent-rgb: 0,119,204; --panel: rgba(255,255,255,0.85); --panel-40: rgba(255,255,255,0.7); --panel-strong: rgba(255,255,255,0.95); --card: rgba(255,255,255,0.92); --card-strong: rgba(255,255,255,0.98); --option-bg: #ffffff; --input-bg: rgba(0,0,0,0.05); --shadow: rgba(31,45,61,0.18); --line: rgba(31,45,61,0.08); --muted: #6b7280; --muted2: #556172; } body.theme-dark { --bg: linear-gradient(135deg, #1a1a2e, #16213e); --fg: #e0e0e0; --accent: #00d9ff; --accent-rgb: 0,217,255; --panel: rgba(22,33,62,0.6); --panel-40: rgba(22,33,62,0.4); --panel-strong: rgba(22,33,62,0.8); --card: rgba(30,30,46,0.9); --card-strong: rgba(30,30,46,0.98); --option-bg: #16213e; --input-bg: rgba(255,255,255,0.1); --shadow: rgba(0,0,0,0.4); --line: rgba(255,255,255,0.05); --muted: #888; --muted2: #666; } </style>\
<body>\
<div id='container'>\
<div style='display: flex; justify-content: space-between; align-items: center; margin-bottom: 0.5rem;'>\
<div style='display: flex; align-items: center;'>\
<a href='/' style='display: inline-block; margin-right: 1rem;'><img src='/favicon.png' alt='Home' style='width: 64px; height: 64px; border: none;'></a>\
<h1 style='margin: 0;'>配置</h1>\
</div>"

/* After logout section */
#define CONFIG_CHUNK_SCRIPT "\
</div>\
<script>\
var qs = window.location.search.substr(1);\
var formSubmitted = qs.indexOf('ap_ssid=') !== -1 || (qs.indexOf('ssid=') !== -1 && qs.indexOf('password=') !== -1) || qs.indexOf('staticip=') !== -1 || qs.indexOf('reset=') !== -1 || qs.indexOf('disable_interface=') !== -1;\
if (formSubmitted) {\
document.getElementById('container').style.display = 'none';\
document.body.innerHTML ='<div id=\"container\"><h1>配置</h1><p style=\"text-align:center; margin: 2rem 0; color: var(--accent);\">设置已保存，正在重启…</p></div>';\
setTimeout(\"location.href = '/'\", 10000);\
}\
</script>"

/* AP Settings section - uses %s for: ap_ssid, ap_ip, ap_hostname, ap_dns, ap_mac, ap_en_checked, open_checked, hidden_checked */
/* ETH_UPLINK builds add an extra %d for ap_channel */
#if CONFIG_ETH_UPLINK
#define CONFIG_CHUNK_AP_CHANNEL_ROW \
"<tr><td>信道</td><td><input type='number' name='ap_channel' min='0' max='13' value='%d' style='width:4em'/> <span style='color:var(--muted);font-size:0.85rem;'>（0 = 自动）</span></td></tr>"
#else
#define CONFIG_CHUNK_AP_CHANNEL_ROW ""
#endif
#define CONFIG_CHUNK_AP "\
<h2>热点（AP）设置</h2>\
<form action='' method='GET'>\
<table>\
<tr><td>SSID</td><td><input type='text' name='ap_ssid' value='%s' placeholder='网络名称'/></td></tr>\
<tr><td>密码</td><td><input type='password' id='ap_pw' name='ap_password' placeholder='保持不变' oninput=\"document.getElementById('ap_op').checked=false;\"/></td></tr>\
<tr><td>AP IP 地址</td><td><input type='text' name='ap_ip_addr' value='%s' placeholder='192.168.4.1'/></td></tr>\
<tr><td>主机名</td><td><input type='text' name='ap_hostname' value='%s' placeholder='esp32-nat-router' maxlength='32' pattern='[A-Za-z0-9-]*'/></td></tr>\
<tr><td>DNS 服务器</td><td><input type='text' name='ap_dns' value='%s' placeholder='留空 = 使用上行 DNS'/></td></tr>\
<tr><td>MAC 地址</td><td><input type='text' name='ap_mac' value='%s' placeholder='AA:BB:CC:DD:EE:FF'/></td></tr>\
" CONFIG_CHUNK_AP_CHANNEL_ROW "\
<tr><td>加密方式</td><td><select name='ap_auth'><option value='0' %s>WPA2/WPA3</option><option value='1' %s>WPA2 only</option><option value='2' %s>WPA3 only</option></select></td></tr>\
<tr><td>NAT</td><td><input type='checkbox' name='ap_nat' value='1' %s> <span style='color:var(--muted);font-size:0.85rem;'>启用（取消勾选为路由模式）</span></td></tr>\
<tr><td>启用</td><td><input type='checkbox' name='ap_enabled' value='1' %s> <span style='color:var(--muted);font-size:0.85rem;'>AP 接口已启用</span></td></tr>\
<tr><td>选项</td><td><input type='checkbox' id='ap_op' name='ap_open' value='1' %s onchange=\"if(this.checked)document.getElementById('ap_pw').value='';\"> <span style='color:var(--muted);font-size:0.85rem;'>开放（无密码）</span> &nbsp; <input type='checkbox' name='ap_hidden' value='1' %s> <span style='color:var(--muted);font-size:0.85rem;'>隐藏 SSID</span></td></tr>\
<tr><td></td><td><input type='submit' value='保存并重启' class='ok-button'/></td></tr>\
</table>\
</form>"

#if !CONFIG_ETH_UPLINK
/* STA band preference row (5 GHz capable targets only) */
/* Uses %s x3 for: auto_selected, 2.4_selected, 5_selected */
#if WIFI_HAS_5GHZ
#define CONFIG_CHUNK_STA_BAND_ROW \
"<tr><td>频段</td><td><select name='sta_band'>\
<option value='0' %s>自动（信号最强）</option>\
<option value='1' %s>仅 2.4 GHz</option>\
<option value='2' %s>仅 5 GHz</option>\
</select></td></tr>"
#else
#define CONFIG_CHUNK_STA_BAND_ROW ""
#endif

/* STA Settings section - uses %s for: ssid, sta_open checked, ent_username, ent_identity,
   eap_method selected x4, ttls_phase2 selected x4, cert_bundle checked, no_time_chk checked,
   [if WIFI_HAS_5GHZ: band_auto_sel, band_2g_sel, band_5g_sel,]
   sta_mac */
#define CONFIG_CHUNK_STA "\
<h2>上行（STA）设置</h2>\
<form action='' method='GET'>\
<table>\
<tr><td>SSID</td><td><input type='text' name='ssid' value='%s' placeholder='上行 WiFi 名称'/></td></tr>\
<tr><td>密码</td><td><input type='password' id='sta_pw' name='password' placeholder='保持不变' oninput=\"document.getElementById('sta_op').checked=false;\"/></td></tr>\
<tr><td></td><td><input type='checkbox' id='sta_op' name='sta_open' value='1' %s onchange=\"if(this.checked)document.getElementById('sta_pw').value='';\"> <span style='color:var(--muted);font-size:0.85rem;'>开放网络（无密码）</span></td></tr>\
" CONFIG_CHUNK_STA_BAND_ROW "\
<tr><td colspan='2' style='padding-top: 1rem; color: var(--muted); font-size: 0.85rem;'>WPA2 企业级（可选）</td></tr>\
<tr><td>用户名</td><td><input type='text' name='ent_username' value='%s' placeholder='企业级用户名'/></td></tr>\
<tr><td>身份标识</td><td><input type='text' name='ent_identity' value='%s' placeholder='可选（默认同用户名）'/></td></tr>\
<tr><td>EAP 方式</td><td><select name='eap_method'>\
<option value='0' %s>自动</option>\
<option value='1' %s>PEAP</option>\
<option value='2' %s>TTLS</option>\
<option value='3' %s>TLS</option>\
</select></td></tr>\
<tr><td>TTLS 二阶段认证</td><td><select name='ttls_phase2'>\
<option value='0' %s>MSCHAPv2</option>\
<option value='1' %s>MSCHAP</option>\
<option value='2' %s>PAP</option>\
<option value='3' %s>CHAP</option>\
</select></td></tr>\
<tr><td>选项</td><td>\
<input type='checkbox' name='cert_bundle' value='1' %s> <span style='color:var(--muted);font-size:0.85rem;'>使用内置 CA 证书</span><br>\
<input type='checkbox' name='no_time_chk' value='1' %s> <span style='color:var(--muted);font-size:0.85rem;'>跳过证书时间校验</span>\
</td></tr>\
<tr><td>MAC 地址</td><td><input type='text' name='sta_mac' value='%s' placeholder='AA:BB:CC:DD:EE:FF'/></td></tr>\
<tr><td></td><td><input type='submit' value='保存并重启' class='ok-button'/></td></tr>\
</table>\
</form>"
#endif

/* Static IP section - uses %s for: static_ip, subnet_mask, gateway */
#define CONFIG_CHUNK_STATIC "\
<h2>静态 IP 设置</h2>\
<form action='' method='GET'>\
<table>\
<tr><td>静态 IP</td><td><input type='text' name='staticip' value='%s' placeholder='192.168.1.100'/></td></tr>\
<tr><td>子网掩码</td><td><input type='text' name='subnetmask' value='%s' placeholder='255.255.255.0'/></td></tr>\
<tr><td>网关</td><td><input type='text' name='gateway' value='%s' placeholder='192.168.1.1'/></td></tr>\
<tr><td></td><td><input type='submit' value='保存并重启' class='ok-button'/></td></tr>\
</table>\
<small>留空使用 DHCP</small>\
</form>"

/* Remote Console section (SSH) - uses: rc_en_chk, rc_dis_chk, rc_color, rc_status, rc_kick, rc_port, rc_ap_chk, rc_sta_chk, rc_vpn_chk, rc_timeout, rc_fp */
#define CONFIG_CHUNK_RC "\
<h2>远程控制台</h2>\
<form action='' method='GET'>\
<input type='hidden' name='rc_save' value='1'/>\
<table>\
<tr><td>服务</td><td>\
<label style='margin-right: 1rem;'><input type='radio' name='rc_enabled' value='1' %s> Enabled</label>\
<label><input type='radio' name='rc_enabled' value='0' %s> Disabled</label>\
</td></tr>\
<tr><td>状态</td><td><strong style='color: %s;'>%s</strong>%s</td></tr>\
<tr><td>端口</td><td><input type='number' name='rc_port' value='%d' min='1' max='65535' style='width: 100px;'/></td></tr>\
<tr><td>绑定接口</td><td>\
<label style='margin-right: 0.8rem;'><input type='checkbox' name='rc_bind_ap' value='1' %s> AP</label>\
<label style='margin-right: 0.8rem;'><input type='checkbox' name='rc_bind_sta' value='1' %s> STA</label>\
<label><input type='checkbox' name='rc_bind_vpn' value='1' %s> VPN</label>\
</td></tr>\
<tr><td>空闲超时</td><td><input type='number' name='rc_timeout' value='%lu' min='0' max='86400' style='width: 100px;'/> sec (0 = no)</td></tr>\
<tr><td>SSH 主机密钥</td><td><code style='font-size: 0.8rem; word-break: break-all;'>%s</code></td></tr>\
<tr><td></td><td><input type='submit' value='保存' class='ok-button'/></td></tr>\
</table>\
</form>"

/* PCAP section - uses: pcap_off/acl/promisc_sel, pcap_color, pcap_status, captured, dropped, snaplen, sta_ip */
#define CONFIG_CHUNK_PCAP "\
<h2>PCAP 抓包</h2>\
<form action='' method='GET'>\
<input type='hidden' name='pcap_save' value='1'/>\
<table>\
<tr><td>模式</td><td>\
<select name='pcap_mode'>\
<option value='off' %s>关</option>\
<option value='acl' %s>ACL 监控</option>\
<option value='promisc' %s>混杂模式</option>\
</select>\
</td></tr>\
<tr><td>客户端</td><td><strong style='color: %s;'>%s</strong></td></tr>\
<tr><td>统计</td><td>%lu captured, %lu dropped</td></tr>\
<tr><td>快照长度</td><td><input type='text' name='pcap_snaplen' value='%d' placeholder='64-1600'/></td></tr>\
<tr><td></td><td><input type='submit' value='保存' class='ok-button'/></td></tr>\
</table>\
<small>Connect using: nc %s 19000 | wireshark -k -i -</small>\
</form>"

/* Antenna switch section - uses: ant_gpio, ant_en, sel_onboard, sel_external,
   status_color, status_text */
#define CONFIG_CHUNK_ANT "\
<h2>天线切换</h2>\
<form action='' method='GET'>\
<input type='hidden' name='ant_save' value='1'/>\
<table>\
<tr><td>控制 GPIO</td><td><input type='number' name='ant_gpio' value='%d' min='-1' max='63' style='width: 100px;'/> <span style='color:var(--muted);font-size:0.85rem;'>-1 = 禁用</span></td></tr>\
<tr><td>使能 GPIO</td><td><input type='number' name='ant_en' value='%d' min='-1' max='63' style='width: 100px;'/> <span style='color:var(--muted);font-size:0.85rem;'>可选，保持低电平（-1 = 无）</span></td></tr>\
<tr><td>天线</td><td><select name='ant_sel'>\
<option value='0' %s>板载</option>\
<option value='1' %s>外置</option>\
</select></td></tr>\
<tr><td>状态</td><td><strong style='color: %s;'>%s</strong></td></tr>\
<tr><td></td><td><input type='submit' value='保存' class='ok-button'/></td></tr>\
</table>\
<small>" ANTENNA_BOARD_HINT " Applied immediately, no reboot needed.</small>\
</form>"

/* Device management and footer */
#define CONFIG_CHUNK_TAIL "\
<h2>设备管理</h2>\
<div id='mainContent'>\
<h3 style='font-size:1rem;color:var(--muted);margin:1rem 0 0.5rem;'>固件升级（OTA）</h3>"

/* OTA info (running partition, version) is streamed dynamically here */
#define CONFIG_CHUNK_TAIL2 "\
<table>\
<tr><td>上传</td><td>\
<label style='display:inline-block;padding:0.6rem 1rem;background:var(--panel);border:1px solid rgba(var(--accent-rgb), 0.2);border-radius:8px;color:var(--fg);font-size:0.9rem;cursor:pointer;transition:all 0.3s;margin-bottom:0.5rem;'>\
<input type='file' id='otaFile' accept='.bin' style='display:none;'/>\
<span id='otaFileName'>选择 .bin 文件…</span>\
</label><br/>\
<button type='button' onclick='uploadOTA()' class='ok-button'>上传固件</button>\
<div id='otaProgress' style='margin-top:0.5rem;'>\
<div id='otaBar' style='display:none;height:6px;background:rgba(var(--accent-rgb), 0.2);border-radius:3px;overflow:hidden;'>\
<div id='otaBarFill' style='height:100%;width:0;background:var(--accent);transition:width 0.3s;'></div>\
</div>\
</div>\
<div id='otaStatus' style='margin-top:0.5rem;font-size:0.9rem;'></div>\
</td></tr>\
</table>\
<h3 style='font-size:1rem;color:var(--muted);margin:1.5rem 0 0.5rem;'>配置备份 / 恢复</h3>\
<table>\
<tr><td>导出</td><td>\
<input type='password' id='expPass' placeholder='密码（明文则留空）' style='width:100%;margin-bottom:0.4rem;background:var(--panel);border:1px solid rgba(var(--accent-rgb), 0.2);border-radius:8px;color:var(--fg);padding:0.6rem;font-size:0.9rem;box-sizing:border-box;'/><br/>\
<button type='button' onclick='downloadConfig()' class='ok-button'>写入配置</button>\
<div id='exportStatus' style='margin-top:0.5rem;font-size:0.9rem;'></div>\
</td></tr>\
<tr><td>导入</td><td>\
<input type='password' id='impPass' placeholder='密码（加密时填写）' style='width:100%;margin-bottom:0.4rem;background:var(--panel);border:1px solid rgba(var(--accent-rgb), 0.2);border-radius:8px;color:var(--fg);padding:0.6rem;font-size:0.9rem;box-sizing:border-box;'/><br/>\
<label style='display:inline-block;padding:0.6rem 1rem;background:var(--panel);border:1px solid rgba(var(--accent-rgb), 0.2);border-radius:8px;color:var(--fg);font-size:0.9rem;cursor:pointer;transition:all 0.3s;margin-bottom:0.5rem;'>\
<input type='file' id='cfgFile' accept='.json' style='display:none;'/>\
<span id='cfgFileName'>选择文件…</span>\
</label><br/>\
<button type='button' onclick='uploadConfig()' class='ok-button'>读取配置</button>\
<div id='importStatus' style='margin-top:0.5rem;font-size:0.9rem;'></div>\
</td></tr>\
</table>\
<h3 style='font-size:1rem;color:var(--muted);margin:1.5rem 0 0.5rem;'>重启</h3>\
<form action='' method='GET'>\
<table>\
<tr><td>设备</td><td><input type='submit' name='reset' value='立即重启' class='red-button'/></td></tr>\
</table>\
</form>\
</div>\
<div id='rebootScreen' style='display:none;text-align:center;padding:2rem 0;'>\
<h2 style='color:#4caf50;margin-bottom:1rem;' id='rebootTitle'>成功</h2>\
<p style='font-size:1.1rem;margin-bottom:0.5rem;' id='rebootMsg'>设备正在重启…</p>\
<p style='font-size:1.5rem;font-weight:bold;color:var(--accent);' id='countdown'></p>\
<p style='color:var(--muted);font-size:0.9rem;'>正在返回主页…</p>\
</div>\
<script>\
document.getElementById('otaFile').addEventListener('change',function(){document.getElementById('otaFileName').textContent=this.files[0]?this.files[0].name:'Choose .bin file...';});\
function uploadOTA(){\
var f=document.getElementById('otaFile').files[0];\
if(!f){document.getElementById('otaStatus').textContent='请先选择固件文件';return;}\
if(!f.name.endsWith('.bin')){document.getElementById('otaStatus').innerHTML='<span style=\"color:#ff5252;\">请选择 .bin 文件</span>';return;}\
document.getElementById('otaStatus').textContent='上传中…';\
document.getElementById('otaBar').style.display='block';\
var xhr=new XMLHttpRequest();\
xhr.open('POST','/api/ota-upload',true);\
xhr.upload.onprogress=function(e){if(e.lengthComputable){var pct=Math.round(e.loaded/e.total*100);document.getElementById('otaBarFill').style.width=pct+'%';document.getElementById('otaStatus').textContent='上传中… '+pct+'%';}};\
xhr.onload=function(){\
try{var d=JSON.parse(xhr.responseText);\
if(d.ok){\
document.getElementById('mainContent').style.display='none';\
document.getElementById('rebootScreen').style.display='block';\
document.getElementById('rebootTitle').textContent='固件已更新';\
document.getElementById('rebootMsg').textContent='设备正在以新固件重启。';\
var c=10;var el=document.getElementById('countdown');\
var t=setInterval(function(){c--;el.textContent=c;if(c<=0){clearInterval(t);window.location.href='/';}},1000);\
}else{\
document.getElementById('otaBarFill').style.width='0';document.getElementById('otaBar').style.display='none';\
document.getElementById('otaStatus').innerHTML='<span style=\"color:#ff5252;\">'+d.msg+'</span>';\
}}catch(e){document.getElementById('otaStatus').innerHTML='<span style=\"color:#ff5252;\">上传失败</span>';}\
};\
xhr.onerror=function(){document.getElementById('otaStatus').innerHTML='<span style=\"color:#ff5252;\">连接错误</span>';};\
xhr.send(f);\
}\
document.getElementById('cfgFile').addEventListener('change',function(){document.getElementById('cfgFileName').textContent=this.files[0]?this.files[0].name:'Choose file...';});\
function downloadConfig(){\
var pass=document.getElementById('expPass').value;\
document.getElementById('exportStatus').textContent='下载中…';\
fetch('/api/config-export',{method:'POST',body:JSON.stringify({pass:pass}),headers:{'Content-Type':'application/json'}})\
.then(function(res){\
if(!res.ok){return res.text().then(function(t){throw new Error(t);});}\
var cd=res.headers.get('Content-Disposition')||'';\
var fn='esp32_nat_config.json';\
var m=cd.match(/filename=\"([^\"]+)\"/);\
if(m)fn=m[1];\
return res.blob().then(function(b){return{blob:b,fn:fn};});\
})\
.then(function(obj){\
var url=URL.createObjectURL(obj.blob);\
var a=document.createElement('a');\
a.href=url;a.download=obj.fn;\
document.body.appendChild(a);a.click();\
setTimeout(function(){URL.revokeObjectURL(url);a.remove();},100);\
document.getElementById('exportStatus').textContent=pass?'已下载（加密）。':'已下载（明文）。';\
})\
.catch(function(){document.getElementById('exportStatus').innerHTML='<span style=\"color:#ff5252;\">导出失败</span>';});\
}\
function uploadConfig(){\
var f=document.getElementById('cfgFile').files[0];\
var pass=document.getElementById('impPass').value;\
if(!f){document.getElementById('importStatus').textContent='请先选择文件';return;}\
var r=new FileReader();\
r.onload=function(){\
document.getElementById('importStatus').textContent='上传中…';\
var hdrs={'Content-Type':'application/json'};\
if(pass)hdrs['X-Config-Pass']=pass;\
fetch('/api/config-import',{method:'POST',body:r.result,headers:hdrs})\
.then(function(res){return res.json();})\
.then(function(d){\
if(d.ok){\
document.getElementById('mainContent').style.display='none';\
document.getElementById('rebootScreen').style.display='block';\
document.getElementById('rebootTitle').textContent='配置已导入';\
document.getElementById('rebootMsg').textContent='设备正在重启以应用新配置。';\
var c=5;var el=document.getElementById('countdown');\
var t=setInterval(function(){c--;el.textContent=c;if(c<=0){clearInterval(t);window.location.href='/';}},1000);\
}else{\
document.getElementById('importStatus').innerHTML='<span style=\"color:#ff5252;\">'+d.msg+'</span>';\
}\
});\
};\
r.readAsText(f);\
}\
</script>\
"

/* Danger Zone section - uses %s for: web_bind_ap_chk, web_bind_sta_chk, web_bind_vpn_chk.
 * ETH_UPLINK variant labels the uplink checkbox "ETH" instead of "STA". */
#define CONFIG_CHUNK_DANGER_COMMON_HEAD "\
<div style='margin-top: 2rem; padding: 1rem; background: #fff3cd; border: 2px solid #ff9800; border-radius: 8px;'>\
<h2 style='color: #ff6b00; margin-bottom: 0.5rem;'>&#x26A0; 危险操作</h2>\
<h3 style='font-size:1rem;color:#cc6600;margin:0.75rem 0 0.5rem;'>Web UI 访问限制</h3>\
<p style='margin-bottom:0.75rem;color:var(--muted2);font-size:0.9rem;'>限制可访问 Web 管理界面的网络接口。取消勾选你当前正在用的接口会把自己锁在外面（可通过控制台重新启用：<code>web_ui bind all</code>).</p>\
<form action='' method='GET'>\
<input type='hidden' name='web_bind_save' value='1'/>\
<table>\
<tr><td style='color:#d32f2f;font-weight:bold;'>接口</td><td>\
<label style='margin-right:0.8rem;color:var(--muted2);'><input type='checkbox' name='web_bind_ap' value='1' %s> AP</label>"

#define CONFIG_CHUNK_DANGER_COMMON_TAIL "\
<label style='color:var(--muted2);'><input type='checkbox' name='web_bind_vpn' value='1' %s> VPN</label>\
</td></tr>\
<tr><td></td><td><input type='submit' value='保存' class='red-button' onclick='return confirm(\"Restricting access may lock you out. Continue?\");'/></td></tr>\
</table>\
</form>\
<h3 style='font-size:1rem;color:#cc6600;margin:1.5rem 0 0.5rem;'>禁用 Web 界面</h3>\
<p style='margin-bottom:1rem;color:var(--muted2);font-size:0.9rem;'>完全禁用 Web 管理界面。可通过控制台重新启用：<code>web_ui enable</code>.</p>\
<form action='' method='GET'>\
<table>\
<tr><td style='color:#d32f2f;font-weight:bold;'>禁用</td>\
<td><input type='submit' name='disable_interface' value='禁用' class='red-button' onclick='return confirm(\"Are you sure? The web interface will be disabled and can only be re-enabled via the console.\");'/></td></tr>\
</table>\
</form>\
</div>\
<div style='margin-top: 2rem; text-align: center;'>\
<a href='/' style='padding: 0.75rem 2rem; background: linear-gradient(135deg, #667eea 0%%, #764ba2 100%%); color: #fff; border: none; border-radius: 8px; text-decoration: none; font-size: 0.95rem; font-weight: 600;'>&#127968; 主页</a>\
</div>\
</div>\
<button id='themeBtn' onclick='toggleTheme()' title='切换白天/夜间模式' style='position: fixed; top: 12px; right: 12px; z-index: 999; width: 42px; height: 42px; border-radius: 999px; border: 1px solid rgba(var(--accent-rgb), 0.35); background: var(--card); font-size: 1.25rem; cursor: pointer; padding: 0;'>🌙</button><script>(function(){var btn=document.getElementById('themeBtn');function set(t){document.body.classList.toggle('theme-dark',t==='dark');btn.textContent=(t==='dark'?'☀️':'🌙');try{localStorage.setItem('routerTheme',t);}catch(e){}}window.toggleTheme=function(){set(document.body.classList.contains('theme-dark')?'light':'dark');};var t='light';try{t=localStorage.getItem('routerTheme')||'light';}catch(e){}if(t==='dark')set('dark');})();</script></body>\
</html>"

#if CONFIG_ETH_UPLINK
/* ETH_UPLINK: uplink checkbox labeled "ETH" (maps to RC_BIND_STA / web_bind_sta) */
#define CONFIG_CHUNK_DANGER \
    CONFIG_CHUNK_DANGER_COMMON_HEAD \
    "<label style='margin-right:0.8rem;color:var(--muted2);'><input type='checkbox' name='web_bind_sta' value='1' %s> ETH</label>" \
    CONFIG_CHUNK_DANGER_COMMON_TAIL
#else
/* STA variant */
#define CONFIG_CHUNK_DANGER \
    CONFIG_CHUNK_DANGER_COMMON_HEAD \
    "<label style='margin-right:0.8rem;color:var(--muted2);'><input type='checkbox' name='web_bind_sta' value='1' %s> STA</label>" \
    CONFIG_CHUNK_DANGER_COMMON_TAIL
#endif

