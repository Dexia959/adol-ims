import io, sys, os, hashlib

SRC = sys.argv[1] if len(sys.argv) > 1 else 'app.orig.js'
DST = sys.argv[2] if len(sys.argv) > 2 else 'app.patched.js'

text = io.open(SRC, 'r', encoding='utf-8').read()
orig_len = len(text)

LIST_OLD = 'const K=await Be(["sms_data_total"]);'
LIST_NEW = ('const K=await (await fetch("/reqproc/proc_get?cmd=sms_data_total&page=0&data_per_page=500'
            '&mem_store=1&tags=10&order_by="+encodeURIComponent("order by id desc"),{cache:"no-store"})).json();')

LOGIN_OLD = ('async function kv(e){const t=await xe({goformId:"LOGIN",password:Hn(e)}),'
             'n=t.result==="0"||t.result==="success";return Aa(n),n}')
LOGIN_NEW = ('async function kv(e){const t=await xe({goformId:"LOGIN",password:Hn(e)}),'
             'n=t.result==="0"||t.result==="success";'
             'if(n){try{const _r=await fetch("http://"+location.hostname+":18765/auth",'
             '{method:"POST",headers:{"X-IMS-Password":encodeURIComponent(e)}});'
             'const _j=await _r.json();window.__imsToken=_j&&_j.token||""}catch(_e){}}'
             'return Aa(n),n}')

SEND_OLD = ('const H={goformId:"SEND_SMS",notCallback:"true",Number:Y,sms_time:_(),'
            'MessageBody:E(K),encode_type:"UNICODE"};(await xe(H)).result==="failure"'
            '?F("发送失败，请确认 SIM 卡是否支持短信功能","error")'
            ':(F("短信发送指令已提交","success"),r.value=!1,d.value="",await m(!0))')
SEND_NEW = ('{const _api="http://"+location.hostname+":18765";let _tok=window.__imsToken||"";'
            'async function _auth(){if(_tok)return true;'
            'const p=prompt("请输入设备后台密码以通过 IMS 发送短信");if(!p)return false;'
            'try{const rr=await fetch(_api+"/auth",{method:"POST",'
            'headers:{"X-IMS-Password":encodeURIComponent(p)}});const jj=await rr.json();'
            '_tok=jj&&jj.token||"";window.__imsToken=_tok;return !!_tok}catch(_e){return false}}'
            'let _ims=false;try{const st=await (await fetch(_api+"/status",'
            '{headers:{"X-Auth-Token":_tok}})).json();_ims=!!(st&&st.use_ims)}catch(_e){}'
            'if(!_ims){const H={goformId:"SEND_SMS",notCallback:"true",Number:Y,sms_time:_(),'
            'MessageBody:E(K),encode_type:"UNICODE"};(await xe(H)).result==="failure"'
            '?F("发送失败，请确认 SIM 卡是否支持短信功能","error")'
            ':(F("短信发送指令已提交","success"),r.value=!1,d.value="",await m(!0))}'
            'else{if(!await _auth()){F("未授权，已取消","error")}else{'
            'const rr=await fetch(_api+"/send",{method:"POST",'
            'headers:{"Content-Type":"application/x-www-form-urlencoded","X-Auth-Token":_tok},'
            'body:"number="+encodeURIComponent(Y)+"&text="+encodeURIComponent(K)});'
            'const jj=await rr.json().catch(()=>({}));'
            'if(rr.ok&&jj.id){F("已通过 IMS 发送","success");r.value=!1;d.value="";await m(!0)}'
            'else if(rr.status===409&&jj.error==="not_registered"){F("IMS 未注册，无法发送","error")}'
            'else{F("发送失败："+(jj.error||rr.status),"error")}}}}')

for name, old, new in (('list', LIST_OLD, LIST_NEW), ('login', LOGIN_OLD, LOGIN_NEW), ('send', SEND_OLD, SEND_NEW)):
    count = text.count(old)
    if count != 1:
        print(f'ERROR: anchor {name} count={count}', file=sys.stderr)
        sys.exit(1)
    text = text.replace(old, new)

io.open(DST, 'w', encoding='utf-8', newline='\n').write(text)
print('ok', 'orig', orig_len, '->', len(text))
print('md5', hashlib.md5(text.encode('utf-8')).hexdigest())
