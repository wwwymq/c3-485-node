@echo off
setlocal
cd /d "%~dp0"

:: ---- self elevation: relaunch as admin if needed ----
net session >nul 2>&1
if %errorlevel% neq 0 (
    powershell -NoProfile -Command "Start-Process -FilePath '%~f0' -Verb RunAs"
    exit /b
)

set LOG=%~dp0change_com_log.txt
echo === COM port fix v2 %date% %time% === > "%LOG%"

:: COM Name Arbiter: binary WITHOUT commas - free COM41-43, mark COM1/2 used
reg add "HKLM\SYSTEM\CurrentControlSet\Control\COM Name Arbiter" /v ComDB /t REG_BINARY /d FFFFFFFFFF000000000000000000000000000000000000000000000000000000 /f >>"%LOG%" 2>&1

:: remove both device nodes so they fully re-enumerate on next scan
pnputil /remove-device "USB\VID_303A&PID_1001&MI_00\8&91A6368&0&0000" >>"%LOG%" 2>&1
pnputil /remove-device "USB\VID_1A86&PID_7523\7&16AAB68E&0&1" >>"%LOG%" 2>&1

:: rescan: devices are physically present, they come back reading new PortName COM1/COM2
pnputil /scan-devices >>"%LOG%" 2>&1

echo DONE >> "%LOG%"
exit /b
