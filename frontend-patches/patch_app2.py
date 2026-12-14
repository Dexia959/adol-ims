import io, sys, hashlib

SRC = sys.argv[1] if len(sys.argv) > 1 else 'app.patched.js'
DST = sys.argv[2] if len(sys.argv) > 2 else 'app.patched2.js'

text = io.open(SRC, 'r', encoding='utf-8').read()

TEST_OLD = ('async function A(){g.value=!0;try{const Y={number:"10086",text:"【测试通知】'
            '您的随身WiFi短信推送转发通道配置成功！验证码为 889922，请勿泄露。",code:"889922"},'
            'K=await z(f.value,Y);K.ok?F("测试通知推送成功！请检查手机客户端是否收到弹窗","success"):'
            'F(`推送失败: ${K.error||"请检查配置地址与网络"}`,"error")}finally{g.value=!1}}')
TEST_NEW = ('async function A(){g.value=!0;try{const _api="http://"+location.hostname+":18765";'
            'let _tok=window.__imsToken||"";async function _a(){if(_tok)return true;'
            'const p=prompt("请输入设备后台密码以测试推送转发");if(!p)return false;'
            'try{const rr=await fetch(_api+"/auth",{method:"POST",'
            'headers:{"X-IMS-Password":encodeURIComponent(p)}});const jj=await rr.json();'
            '_tok=jj&&jj.token||"";window.__imsToken=_tok;return !!_tok}catch(_e){return false}}'
            'if(!await _a()){F("未授权，无法测试","error");return}'
            'const rr=await fetch(_api+"/notify_test",{method:"POST",'
            'headers:{"X-Auth-Token":_tok}});const jj=await rr.json().catch(()=>({}));'
            'jj&&jj.ok?F("测试通知推送成功！请检查手机客户端是否收到弹窗","success"):'
            'F("推送失败: "+((jj&&jj.message)||("HTTP "+rr.status)),"error")}finally{g.value=!1}}')

AUTO_OLD = ('function T(Y){if("Notification"in window&&Notification.permission==="granted"&&'
            'new Notification(`新短信 (${Y.number})`,{body:Y.code?`【验证码: ${Y.code}】${Y.text}`:'
            'Y.text,icon:"./favicon.ico"}),f.value.enabled){if(f.value.onlyCode&&!Y.code)return;'
            'z(f.value,Y).then(K=>{K.ok&&F(`新短信已自动推送转发 (${Y.number})`,"success")})}}')
AUTO_NEW = ('function T(Y){if("Notification"in window&&Notification.permission==="granted")'
            'new Notification(`新短信 (${Y.number})`,{body:Y.code?`【验证码: ${Y.code}】${Y.text}`:'
            'Y.text,icon:"./favicon.ico"})}')

for name, old, new in (('test', TEST_OLD, TEST_NEW), ('auto', AUTO_OLD, AUTO_NEW)):
    count = text.count(old)
    if count != 1:
        print(f'ERROR: anchor {name} count={count}', file=sys.stderr)
        sys.exit(1)
    text = text.replace(old, new)

io.open(DST, 'w', encoding='utf-8', newline='\n').write(text)
print('ok', len(text))
print('md5', hashlib.md5(text.encode('utf-8')).hexdigest())
