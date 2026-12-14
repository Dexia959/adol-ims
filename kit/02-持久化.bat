@echo off
setlocal EnableExtensions
set "KIT=%~dp0"
set "KIT=%KIT:~0,-1%"
echo ==============================================
echo  中兴微 a豆 d623+ 电信 IMS 短信 一键持久化
echo ==============================================
echo 作用：固件升级 / 恢复出厂 / 后台重装后，
echo       恢复缺失或被覆盖的文件与开机自启，保证重启后仍生效。
echo.
call "%KIT%\lib.bat" find_adb
call "%KIT%\lib.bat" check_device
if errorlevel 1 goto fail
call "%KIT%\lib.bat" push_kit
if errorlevel 1 goto fail
call "%KIT%\lib.bat" backup
call "%KIT%\lib.bat" run_device persist.sh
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
    echo 持久化完成：重启后 IMS 已自动注册。
) else (
    echo [WARN] 持久化脚本执行完成，但未在 4 分钟内看到 IMS 注册。
    echo 请检查电信 SIM 是否就绪，或稍后运行 00-检查状态.bat。
)
call "%KIT%\lib.bat" done 0
:fail
echo.
echo [X] 执行失败，请查看上面的输出。
call "%KIT%\lib.bat" done 1
