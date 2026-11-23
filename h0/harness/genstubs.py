#!/usr/bin/env python3
# Genera stubs en ensamblador arm64 para los simbolos indefinidos de los .o de harness/out/obj.
# uso: genstubs.py <objdir> <out.s> <cxx-cmd>   (lista cero-seguros en harness/safe0.txt, nombres desmangleados)
import subprocess, sys, glob, os, re, shlex
objdir, out, cxx = sys.argv[1], sys.argv[2], sys.argv[3]
here = os.path.dirname(os.path.abspath(__file__))
macho = 'apple' in cxx
objs = [o for o in glob.glob(objdir + '/*.o') if not o.endswith('stubs.o')]
def nm(flags):
    return subprocess.run(['nm'] + flags + objs, capture_output=True, text=True).stdout.split('\n')
defined = set(l.split()[-1] for l in nm(['-g', '--defined-only']) if len(l.split()) == 3)
und = set(l.split()[-1] for l in nm(['-u']) if l.strip() and not l.endswith(':'))
und -= defined
# lo que resuelve libSystem/libc/libz/libc++: se averigua enlazando y leyendo los errores del linker
tmp = out + '.probe'
extra = shlex.split(os.environ.get('STUB_LIBS', '-lz'))   # P4: libs reales (mojoshader, EGL, GLES) para que sus simbolos no se conviertan en stubs
cmd = shlex.split(cxx) + objs + extra + ['-o', tmp, '-Wl,-undefined,error'] if macho else shlex.split(cxx) + objs + extra + ['-o', tmp, '-Wl,--error-limit=0']
r = subprocess.run(cmd, capture_output=True, text=True)
txt = r.stderr
if macho: missing_dem = set(re.findall(r'^\s+"(.+)", referenced from', txt, re.M))
else: missing_dem = set(re.findall(r'undefined symbol: (.+)', txt))
def demangle(s):
    return subprocess.run(['c++filt', '-_' if macho else '-n'] if False else ['c++filt'], input=s, capture_output=True, text=True).stdout.strip()
sf = os.environ.get('SAFE0', here + '/safe0.txt')
safe0 = set(l.strip() for l in open(sf) if l.strip() and not l.startswith('#')) if os.path.exists(sf) else set()
lines = ['// autogenerado por genstubs.py', '.text', '.align 2']
pre = '_' if macho else ''
data = []
stubs = []
for m in sorted(und):
    base = m[1:] if macho and m.startswith('_') else m
    dem = demangle(base) if base.startswith('_Z') else base
    if dem not in missing_dem and base not in missing_dem and m not in missing_dem: continue
    stubs.append(dem)
    if not base.startswith('_Z') and not re.match(r'NvAPI_', base):   # sin mangling => dato global (variables del motor): BSS cero; NvAPI_* son funciones extern "C"
        data.append(base); continue
    lines.append('.globl %s%s' % (pre, base)); lines.append('%s%s:' % (pre, base))
    nm_label = 'Lname_%d' % len(stubs)
    lines.append('  stp x29, x30, [sp, #-16]!')
    if macho: lines += ['  adrp x0, %s@PAGE' % nm_label, '  add x0, x0, %s@PAGEOFF' % nm_label]
    else: lines += ['  adrp x0, %s' % nm_label, '  add x0, x0, :lo12:%s' % nm_label]
    if dem in safe0:
        lines += ['  bl %sh0_stub_log' % pre, '  mov x0, #0', '  mov x1, #0', '  fmov d0, xzr', '  ldp x29, x30, [sp], #16', '  ret']
    else:
        lines += ['  bl %sh0_stub_abort' % pre, '  mov x0, #0', '  mov x1, #0', '  fmov d0, xzr', '  ldp x29, x30, [sp], #16', '  ret']   # solo vuelve con H0_STUB_SOFT
    lines.append('%s:' % nm_label if macho else '%s:' % nm_label)
    lines.append('  .asciz "%s"' % dem.replace('\\', '\\\\').replace('"', '\\"'))
    lines.append('  .align 2')
for d in data:
    lines += ['.globl %s%s' % (pre, d), '.bss', '.align 6', '%s%s:' % (pre, d), '  .space 4194304', '.text']
open(out, 'w').write('\n'.join(lines) + '\n')
open(out.replace('.s', '.txt'), 'w').write('\n'.join(stubs) + '\n')
print('stubs: %d funciones/datos (%d datos)' % (len(stubs), len(data)), file=sys.stderr)
