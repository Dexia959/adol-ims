@echo off
setlocal EnableExtensions
set "KIT=%~dp0"
set "KIT=%KIT:~0,-1%"
echo ==============================================
echo  中兴微 a豆 d623+ 电信 IMS 短信 一键回滚
echo ==============================================
echo 将恢复到刷入前状态：
echo   - 删除 IMS 程序、设备端推送工具、配置与自启
echo   - 前端恢复为工具包内的原厂 app.js / index.html / web.md5
echo   - nv path_sh 还原为 /sbin
echo 保留：短信数据库（历史短信不丢）、adol 前端插件本体、管理员密码
echo.
set /p ANS=确认回滚请输入 Y（其它任意键取消）: 
if /i not "%ANS%"=="Y" (
    echo 已取消
    goto :cancelled
)
call "%KIT%\lib.bat" find_adb
call "%KIT%\lib.bat" check_device
if errorlevel 1 goto fail
call "%KIT%\lib.bat" push_kit
call "%KIT%\lib.bat" push_backup
if errorlevel 1 goto fail
call "%KIT%\lib.bat" backup
call "%KIT%\lib.bat" run_device rollback.sh
if errorlevel 1 goto fail
call "%KIT%\lib.bat" reboot_wait
if errorlevel 1 goto fail
ping -n 21 127.0.0.1 >nul
call "%KIT%\lib.bat" push_kit
call "%KIT%\lib.bat" run_device verify.sh
if errorlevel 1 goto fail
echo.
echo 回滚完成。
echo 预期：前端恢复原版外观（无首页内存/存储卡片、无短信推送），/tmp 下无 zxct-ims 进程。
echo 如需重新启用，双击 01-刷入.bat 即可。
call "%KIT%\lib.bat" done 0
:fail
echo.
echo [X] 执行失败，请查看上面的输出。
call "%KIT%\lib.bat" done 1

:cancelled
call "%KIT%\lib.bat" done 0
