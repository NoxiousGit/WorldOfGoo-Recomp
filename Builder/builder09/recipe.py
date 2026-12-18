"""Binding of local, persistent signing identity after all verified transformations."""
from pathlib import Path as P
import json,os,re,sys
sys.path.insert(0,str(P('v100/rc9').resolve()))
from pathlib import Path as P
import runpy
P('evidence/v100/rc9').mkdir(parents=True,exist_ok=True)
runpy.run_path("v100/material_inventory.py")
runpy.run_path("v100/rc9_resources.py")
sys.path.insert(0,str(P('v100').resolve()))
from rc9 import production,surface,pages
from build092 import once
if __name__=='__main__':
 assert __debug__ and len(sys.argv)==1
 cert=os.environ['WOG_LOCAL_CERT']
 assert re.fullmatch('[a-f0-9]{64}',cert)
 ref=json.loads(P('evidence/v09/artifact.json').read_text())['personal']['certificate']
 script=once(production().replace("1.0-RC9","1.0").replace('versionCode="22"','versionCode="23"'),ref,cert)
 for f in ['local.p12','signing.pass']:
    script=once(script,"P('.private/"+f+"')","(P(os.environ['LOCAL_KEY_HOME'])/"+repr(f)+")")
 exec(compile(script,'v094/build094.py','exec'))
