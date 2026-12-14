@echo off
setlocal EnableExtensions
set "KIT=%~dp0"
set "KIT=%KIT:~0,-1%"
echo ==============================================
echo  状态自检（不修改设备）
echo ==============================================
call "%KIT%\lib.bat" find_adb
call "%KIT%\lib.bat" check_device
if errorlevel 1 goto fail
call "%KIT%\lib.bat" push_kit
if errorlevel 1 goto fail
call "%KIT%\lib.bat" run_device verify.sh
if errorlevel 1 goto fail
call "%KIT%\lib.bat" done 0
:fail
echo.
echo [X] 执行失败，请查看上面的输出。
call "%KIT%\lib.bat" done 1
