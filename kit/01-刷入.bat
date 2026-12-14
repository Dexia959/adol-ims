@echo off
setlocal EnableExtensions
set "KIT=%~dp0"
set "KIT=%KIT:~0,-1%"
echo ==============================================
echo  中兴微 a豆 d623+ 电信 IMS 短信 一键刷入
echo ==============================================
echo 内容：IMS 程序 / 设备端推送工具 / 前端补丁 / 配置 / 开机自启
echo 注意：会覆盖设备上的前端补丁文件，结束前自动重启一次。
echo.
call "%KIT%\lib.bat" find_adb
call "%KIT%\lib.bat" check_device
if errorlevel 1 goto fail
"%ADB%" -s %SERIAL% shell nv get wa_inner_version > "%TMPF%" 2>nul
set "FW="
for /f "tokens=* delims= " %%f in ('findstr /r "." "%TMPF%"') do set "FW=%%f"
echo 固件: %FW%
call "%KIT%\lib.bat" push_kit
if errorlevel 1 goto fail
call "%KIT%\lib.bat" backup
call "%KIT%\lib.bat" run_device install.sh
if errorlevel 1 goto fail
call "%KIT%\lib.bat" reboot_wait
if errorlevel 1 goto fail
call "%KIT%\lib.bat" wait_reg
set "REG=%errorlevel%"
call "%KIT%\lib.bat" push_kit
call "%KIT%\lib.bat" run_device verify.sh
if errorlevel 1 goto fail
echo.
if "%REG%"=="0" (
    echo 刷入成功：IMS 已注册，短信收发 / 钉钉推送 / 首页状态卡片应可用。
    echo 首次使用请在「短信与转发」检查转发渠道并点一次测试；
    echo 首页请 Ctrl+F5 强刷以加载新前端补丁。
) else (
    echo [WARN] 刷入完成，但 4 分钟内未看到 IMS 注册。
    echo 常见原因：SIM 未就绪（需电信卡）、开机重试未完成、服务器注册慢。
    echo 可稍等 1~2 分钟后运行 00-检查状态.bat 再看。
)
call "%KIT%\lib.bat" done 0
:fail
echo.
echo [X] 执行失败，请查看上面的输出。
call "%KIT%\lib.bat" done 1
