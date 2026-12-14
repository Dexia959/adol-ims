#!/usr/bin/env python3
"""Step 3: sync the SMS webhook config from the device file into the page.

usage: python patch_app3.py <app.patched2.js> <app.patched3.js>

The SMS page reads ./sms_webhook.json (symlinked into the web root by
kit/device/patch_beta.sh) and merges it into its local state, so the toggle,
channel and token shown by the page match what the device-side forwarder uses.
"""
import io, sys, hashlib

SRC = sys.argv[1]
DST = sys.argv[2]
text = io.open(SRC, 'r', encoding='utf-8').read()

OLD = 'let ue=null;return Ns(()=>{J(),m(),"Notification"in window&&Notification.permission==="default"&&Notification.requestPermission(),ue=window.setInterval(()=>{m(!0)},6e3)})'
NEW = ('let ue=null;return Ns(()=>{J(),m(),'
       'fetch("./sms_webhook.json?_="+Date.now(),{cache:"no-store"}).then(r=>r.ok?r.json():null)'
       '.then(j=>{if(j&&typeof j==="object"){f.value={...f.value,...j};'
       'try{localStorage.setItem("adol_sms_webhook",JSON.stringify(f.value))}catch(_e){}}})'
       '.catch(()=>{}),'
       '"Notification"in window&&Notification.permission==="default"&&Notification.requestPermission(),'
       'ue=window.setInterval(()=>{m(!0)},6e3)})')

if text.count(OLD) != 1:
    sys.exit('anchor not found exactly once')
text = text.replace(OLD, NEW)
io.open(DST, 'w', encoding='utf-8', newline='\n').write(text)
print('ok', len(text), hashlib.md5(text.encode('utf-8')).hexdigest())
