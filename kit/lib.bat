@echo off
rem 公共函数库：由 0x-*.bat 通过 call "%KIT%\lib.bat" label 调用
if "%~1"=="" goto :eof
goto :%~1

:done
echo.
echo 按任意键退出...
pause >nul
exit /b %~1

:find_adb
set "ADB=%KIT%\platform-tools\adb.exe"
if not exist "%ADB%" set "ADB=adb"
set "TMPF=%KIT%\tmp\out.txt"
if not exist "%KIT%\tmp" mkdir "%KIT%\tmp" >nul 2>&1
exit /b 0

:check_device
"%ADB%" start-server >nul 2>&1
"%ADB%" devices > "%TMPF%" 2>nul
set "SERIAL="
for /f "tokens=1" %%s in ('findstr /r "device$" "%TMPF%"') do if not defined SERIAL set "SERIAL=%%s"
if not defined SERIAL (
    echo [X] 未检测到已授权的 ADB 设备。
    echo     请用 USB 连接设备并开机，开启 ADB，确认 "adb devices" 显示 device。
    exit /b 1
)
echo 设备: %SERIAL%
exit /b 0

rem 推送脚本与载荷（先释放页面缓存，避免 22MB 小内存机型写 /tmp 时紧张）
:push_kit
echo 推送工具包到 /tmp/ims-kit ...
"%ADB%" -s %SERIAL% shell "sync; echo 3 > /proc/sys/vm/drop_caches" >nul 2>&1
"%ADB%" -s %SERIAL% shell rm -rf /tmp/ims-kit >nul 2>&1
"%ADB%" -s %SERIAL% shell mkdir -p /tmp/ims-kit >nul 2>&1
"%ADB%" -s %SERIAL% push "%KIT%\device" /tmp/ims-kit/ >nul 2>&1 || exit /b 1
"%ADB%" -s %SERIAL% push "%KIT%\payload" /tmp/ims-kit/ >nul 2>&1 || exit /b 1
"%ADB%" -s %SERIAL% shell chmod -R 755 /tmp/ims-kit/device >nul 2>&1
"%ADB%" -s %SERIAL% shell chmod -R 644 /tmp/ims-kit/payload >nul 2>&1
exit /b 0

rem 回滚专用：把原厂前端备份也推到设备
:push_backup
"%ADB%" -s %SERIAL% shell mkdir -p /tmp/ims-kit/backup >nul 2>&1
"%ADB%" -s %SERIAL% push "%KIT%\backup\app.js.orig" /tmp/ims-kit/backup/app.js.orig >nul 2>&1
"%ADB%" -s %SERIAL% push "%KIT%\backup\index.html.orig" /tmp/ims-kit/backup/index.html.orig >nul 2>&1
"%ADB%" -s %SERIAL% push "%KIT%\backup\web.md5.orig" /tmp/ims-kit/backup/web.md5.orig >nul 2>&1
exit /b 0

rem 用法: call lib.bat run_device install.sh
:run_device
echo.
"%ADB%" -s %SERIAL% shell sh /tmp/ims-kit/device/run.sh %~2
"%ADB%" -s %SERIAL% shell cat /tmp/ims-kit/last-rc > "%TMPF%" 2>nul
set "RC="
for /f "tokens=* delims= " %%r in ('findstr /r "[0-9]" "%TMPF%"') do set "RC=%%r"
if not "%RC%"=="0" (
    echo [X] 设备脚本 %~2 执行失败（返回码 %RC%）。
    exit /b 1
)
exit /b 0

:reboot_wait
echo.
echo 重启设备并等待重新上线 ...
"%ADB%" -s %SERIAL% shell /sbin/reboot >nul 2>&1
ping -n 21 127.0.0.1 >nul
set /a RW_TRY=0
:rw_loop
set "UP="
"%ADB%" -s %SERIAL% shell cat /proc/uptime > "%TMPF%" 2>nul
for /f "tokens=1 delims=." %%u in (%TMPF%) do set "UP=%%u"
if not defined UP set "UP=0"
if %UP% LSS 900 exit /b 0
set /a RW_TRY+=1
if %RW_TRY% gtr 60 (
    echo [X] 重启后 5 分钟内未重新启动，请手动检查。
    exit /b 1
)
ping -n 6 127.0.0.1 >nul
goto rw_loop

:wait_reg
echo.
echo 等待 IMS 注册（最多 240 秒）...
set /a REG_TRY=0
:wr_loop
"%ADB%" -s %SERIAL% shell cat /tmp/zxct-ims.status > "%TMPF%" 2>nul
findstr /i "registered" "%TMPF%" >nul && (
    echo IMS 已注册
    exit /b 0
)
set /a REG_TRY+=1
if %REG_TRY% gtr 24 exit /b 1
ping -n 11 127.0.0.1 >nul
goto wr_loop

:backup
echo.
echo 备份设备当前文件 ...
set "TS=%RANDOM%%RANDOM%"
set "BK=%KIT%\backup\pre-%TS%"
mkdir "%BK%" >nul 2>&1
"%ADB%" -s %SERIAL% pull /mnt/userdata/adol/app.js "%BK%\adol_app.js" >nul 2>&1
"%ADB%" -s %SERIAL% pull /mnt/userdata/adol/index.html "%BK%\adol_index.html" >nul 2>&1
"%ADB%" -s %SERIAL% pull /mnt/userdata/adol/web.md5 "%BK%\adol_web.md5" >nul 2>&1
"%ADB%" -s %SERIAL% pull /mnt/userdata/zxct-ims-start/start.sh "%BK%\zxct_start.sh" >nul 2>&1
"%ADB%" -s %SERIAL% pull /mnt/userdata/etc_rw/sms.db "%BK%\sms.db" >nul 2>&1
"%ADB%" -s %SERIAL% shell sh /tmp/ims-kit/device/nv.sh > "%BK%\nv.txt" 2>&1
echo 备份目录: %BK%
exit /b 0
