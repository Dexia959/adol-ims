#!/usr/bin/env python3
"""Step 4: make mark-read / delete / clear-all use the device daemon API.

usage: python patch_app4.py <app.patched3.js> <app.patched4.js>

The vendor goform commands SET_MSG_READ / DELETE_SMS / ALL_DELETE_SMS are not
served by the target firmware, so these actions call POST /sms_action on the
zxct-ims daemon (token auth) which edits the vendor SMS table directly.
"""
import io, sys, hashlib

SRC = sys.argv[1]
DST = sys.argv[2]
t = io.open(SRC, 'r', encoding='utf-8').read()

anchor = 'window.__imsToken=_j&&_j.token||""}catch(_e){}}return Aa(n),n}'
helper = anchor + (
    'window.__imsAuth=async function(){let _t=window.__imsToken||"";if(_t)return _t;'
    'const _p=prompt("请输入设备后台密码");if(!_p)return "";'
    'try{const _r=await fetch("http://"+location.hostname+":18765/auth",{method:"POST",'
    'headers:{"X-IMS-Password":encodeURIComponent(_p)}});const _j=await _r.json();'
    '_t=_j&&_j.token||"";window.__imsToken=_t;return _t}catch(_e){return ""}};'
    'window.__imsSmsAction=async function(_a,_id){'
    'function _post(_tok){return fetch("http://"+location.hostname+":18765/sms_action",{method:"POST",'
    'headers:{"Content-Type":"application/x-www-form-urlencoded","X-Auth-Token":_tok},'
    'body:"action="+encodeURIComponent(_a)+"&id="+encodeURIComponent(_id==null?"":_id)})}'
    'let _t=await window.__imsAuth();if(!_t)throw new Error("未授权");let _r=await _post(_t);'
    'if(_r.status===401){window.__imsToken="";_t=await window.__imsAuth();if(!_t)throw new Error("未授权");_r=await _post(_t)}'
    'const _j=await _r.json().catch(()=>({}));if(!_r.ok||_j.error)throw new Error(_j.error||("HTTP "+_r.status));};'
)

pairs = [
    (anchor, helper, 'helper'),
    ('await xe({goformId:"SET_MSG_READ",msg_id:`${Y.id};`,tag:"0"}),',
     'await window.__imsSmsAction("read",Y.id),', 'read'),
    ('await xe({goformId:"DELETE_SMS",msg_id:`${Y.id};`}),',
     'await window.__imsSmsAction("delete",Y.id),', 'delete'),
    ('await xe({goformId:"ALL_DELETE_SMS",mem_store:"1"}),',
     'await window.__imsSmsAction("clear"),', 'clear'),
]
for old, new, name in pairs:
    if t.count(old) != 1:
        sys.exit('anchor %s not found exactly once' % name)
    t = t.replace(old, new)

io.open(DST, 'w', encoding='utf-8', newline='\n').write(t)
print('ok', len(t), hashlib.md5(t.encode('utf-8')).hexdigest())
