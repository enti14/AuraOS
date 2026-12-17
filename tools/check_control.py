"""Static source contract checks; not an embedded execution test."""
from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]
s=(root/'src/control.h').read_text()
m=(root/'src/main.cpp').read_text()
ops=[]
for name in ['ints','bools','strings','empty']:
    match=re.search(r'const char\*'+name+r'\[\]=\{([^}]+)\}',s)
    assert match,name
    ops += re.findall(r'"([a-z_]+)"',match.group(1))
assert len(set(ops))==len(ops)
prompt=s.split('R"PROMPT(',1)[1].split(')PROMPT"',1)[0]
executor=s.split('static String applyControl',1)[1].split('static const char* CONTROL_PROMPT',1)[0]+s.split('static void ask(',1)[1]
for op in ops:
    assert re.search(r'(?<![a-z_])'+op+r'(?![a-z_])',prompt),op
    assert '"'+op+'"' in executor,op
assert 'xQueueCreate(4,sizeof(ControlRequest*))' in m
assert 'serviceControl();' in m
assert 'cfg.key=storedKey(p,false)' in m
assert 'voiceAfterStop=true' in m
print(f'{len(ops)} distinct declared AI actions; static contract checks passed.')
