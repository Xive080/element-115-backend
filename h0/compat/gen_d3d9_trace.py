# Variante TRACE de d3d9_ifaces.inc: las clases solo DECLARAN los metodos (d3d9_ifaces_trace.inc) y los cuerpos por defecto
# (log + valor neutro) salen en d3d9_trace_defaults.inc como definiciones weak; harness2/trace.cpp define las fuertes.
import re
src=open('d3d9_ifaces.inc').read().split('\n')
decl=[];defs=[];cls=None
for l in src:
    m=re.match(r'struct (\w+) : ',l)
    if m: cls=m.group(1); decl.append(l); continue
    m=re.match(r'^    (.*?)\s*\{(.*)\}\s*$',l)
    if m and cls:
        sig,body=m.group(1),m.group(2)
        mm=re.match(r'^(.*?)(\w+)\(',sig)
        rt_name=mm.group(1).strip(); name=mm.group(2)
        decl.append('    %s;'%sig)
        defs.append('__attribute__((weak)) %s %s::%s { d3dtrace_default("%s::%s"); %s }'%(rt_name,cls,sig[len(rt_name):].strip() if False else sig[len(mm.group(1)):].strip(),'','',''))
        defs.pop()
        defs.append('__attribute__((weak)) %s %s::%s { d3dtrace_default("%s::%s"); %s }'%(rt_name,cls,sig[len(mm.group(1)):].strip(),cls,name,body.strip()))
        continue
    decl.append(l)
    if l.startswith('#'): defs.append(l)
open('d3d9_ifaces_trace.inc','w').write('\n'.join(decl))
open('d3d9_trace_defaults.inc','w').write('\n'.join(defs)+'\n')
