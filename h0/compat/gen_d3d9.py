# Genera compat/d3d9_ifaces.inc: clases concretas NO virtuales con metodos stub, a partir de las firmas de mingw-w64 d3d9.h.
import re,sys
src=open(sys.argv[1]).read()
blocks=re.findall(r'DECLARE_INTERFACE_IID_\((\w+),(\w+),"[^"]*"\)\s*\{(.*?)\n\};',src,re.S)
seen=set(); out=[]
order=['IDirect3D9','IDirect3DVolume9','IDirect3DSwapChain9','IDirect3DResource9','IDirect3DSurface9','IDirect3DVertexBuffer9','IDirect3DIndexBuffer9','IDirect3DBaseTexture9','IDirect3DCubeTexture9','IDirect3DTexture9','IDirect3DVolumeTexture9','IDirect3DVertexDeclaration9','IDirect3DVertexShader9','IDirect3DPixelShader9','IDirect3DStateBlock9','IDirect3DQuery9','IDirect3DDevice9']
bd={b[0]:b for b in blocks}
for n in order:
    _,base,body=bd[n]
    base='D3D9Unknown' if base=='IUnknown' else base
    out.append('struct %s : %s {'%(n,base))
    for m in re.finditer(r'STDMETHOD(?:_\(\s*([^,)]*?)\s*,\s*(\w+)\s*\)|\(\s*(\w+)\s*\))\s*\(THIS_?\s*(.*?)\)\s*PURE;',body,re.S):
        rt=(m.group(1) or 'HRESULT').strip(); name=m.group(2) or m.group(3); args=' '.join(m.group(4).split())
        if name in('QueryInterface','AddRef','Release'): continue
        if rt=='void': ret=' {}'
        elif rt in('HRESULT',): ret=' { return 0; }'
        else: ret=' { return (%s)0; }'%rt if '*' in rt or rt in('DWORD','UINT','ULONG','BOOL','float','int') else ' { return %s(); }'%rt
        out.append('    %s %s(%s)%s'%(rt,name,args,ret))
        if re.match(r'Create(Texture|VolumeTexture|CubeTexture|VertexBuffer|IndexBuffer|VertexShader|PixelShader|VertexDeclaration)$',name):
            # LP64: el campo del asset es PtrRt32<T> (4 bytes); sobrecarga que escribe el handle en vez de un T* de 8 bytes
            a2=re.sub(r'(IDirect3D\w+9)\s*\*\*',r'PtrRt32<\1>*',args)
            out.append('#if defined(__LP64__)\n    %s %s(%s)%s\n#endif'%(rt,name,a2,ret))
    out.append('};\n')
open(sys.argv[2],'w').write('// GENERADO por gen_d3d9.py desde las firmas de mingw-w64 d3d9.h. Clases concretas no virtuales, metodos stub.\n'+'\n'.join(out))
