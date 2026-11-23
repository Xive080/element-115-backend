// glprobe: compila cada shader del pack (ms2glsl) con GLES 3.2 (EGL pbuffer/surfaceless) y enlaza parejas vs+ps de mismo nombre base.
// uso: glprobe <pack> [maxlogs]
#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
struct Sh { bool vs; std::string name, src; };
static std::string norm(const std::string &l){ std::string o; bool skipnum=false; for(size_t i=0;i<l.size();i++){ char c=l[i]; if(c>='0'&&c<='9'){ if(!skipnum) o+='#'; skipnum=true; } else { skipnum=false; o+=c; } } return o; }
// causa: primera linea ERROR del log, sin numeros de linea ni identificadores entre comillas
static std::string cause(const std::string &log){
  size_t p=log.find("ERROR"); if(p==std::string::npos) p=0; size_t e=log.find('\n',p); std::string l=log.substr(p,e==std::string::npos?std::string::npos:e-p);
  std::string o; bool q=false; for(char c:l){ if(c=='\''){ q=!q; o+=c; if(!q) {} continue;} if(!q) o+=c; else if(o.back()!='\'') {} } 
  return norm(o);
}
static std::string getlog(GLuint s,bool prog){ GLint n=0; prog?glGetProgramiv(s,GL_INFO_LOG_LENGTH,&n):glGetShaderiv(s,GL_INFO_LOG_LENGTH,&n); std::string l(n>0?n:1,0); if(prog) glGetProgramInfoLog(s,n,0,&l[0]); else glGetShaderInfoLog(s,n,0,&l[0]); return l; }
int main(int argc,char**argv){
  if(argc<2) return 1; int maxlogs=argc>2?atoi(argv[2]):8; bool fix=argc>3&&!strcmp(argv[3],"fix"); // fix: inyecta precision para sampler3D/samplerCube (ES exige default en fragment)
  EGLDisplay dpy=eglGetDisplay(EGL_DEFAULT_DISPLAY); EGLint maj,min; if(!eglInitialize(dpy,&maj,&min)){ printf("eglInitialize fallo\n"); return 2; }
  EGLint ca[]={EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_NONE}; EGLConfig cfg; EGLint nc;
  if(!eglChooseConfig(dpy,ca,&cfg,1,&nc)||!nc){ printf("sin config\n"); return 3; }
  EGLint pa[]={EGL_WIDTH,16,EGL_HEIGHT,16,EGL_NONE}; EGLSurface sf=eglCreatePbufferSurface(dpy,cfg,pa);
  EGLint xa[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE}; EGLContext cx=eglCreateContext(dpy,cfg,EGL_NO_CONTEXT,xa);
  if(!eglMakeCurrent(dpy,sf,sf,cx)){ printf("makeCurrent fallo 0x%x\n",eglGetError()); return 4; }
  printf("GL_VENDOR=%s\nGL_RENDERER=%s\nGL_VERSION=%s\nGLSL=%s\n",glGetString(GL_VENDOR),glGetString(GL_RENDERER),glGetString(GL_VERSION),glGetString(GL_SHADING_LANGUAGE_VERSION));
  GLint mv,mf,mu; glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS,&mv); glGetIntegerv(GL_MAX_FRAGMENT_UNIFORM_VECTORS,&mf); glGetIntegerv(GL_MAX_VERTEX_ATTRIBS,&mu); printf("max uniform vec4 vs=%d fs=%d, attribs=%d\n",mv,mf,mu);
  FILE*f=fopen(argv[1],"rb"); if(!f){ printf("no pack\n"); return 5; }
  std::vector<Sh> shs; int c;
  auto r32=[&](){ unsigned v; fread(&v,4,1,f); return v; };
  while((c=fgetc(f))!=EOF){ Sh s; s.vs=c=='v'; unsigned n=r32(); s.name.resize(n); fread(&s.name[0],1,n,f); n=r32(); s.src.resize(n); fread(&s.src[0],1,n,f); unsigned na=r32(); for(unsigned i=0;i<na;i++){ r32(); r32(); unsigned l=r32(); fseek(f,l,SEEK_CUR);} shs.push_back(std::move(s)); }
  int ok[2]={0,0},bad[2]={0,0}; std::map<std::string,std::pair<int,std::string>> causes; std::map<std::string,GLuint> vsO,psO; std::map<std::string,std::string> logs; int printed=0;
  for(auto&s:shs){
    int k=s.vs?0:1; GLuint o=glCreateShader(s.vs?GL_VERTEX_SHADER:GL_FRAGMENT_SHADER); if(fix&&!s.vs){ size_t nl=s.src.find('\n'); s.src.insert(nl+1,"precision mediump sampler3D;\nprecision mediump samplerCube;\n"); } const char*p=s.src.c_str(); glShaderSource(o,1,&p,0); glCompileShader(o);
    GLint st; glGetShaderiv(o,GL_COMPILE_STATUS,&st);
    if(st){ ok[k]++; (s.vs?vsO:psO)[s.name.substr(0,s.name.size()-3)]=o; }
    else { bad[k]++; std::string lg=getlog(o,false); std::string cz=std::string(s.vs?"VS: ":"PS: ")+cause(lg); auto&e=causes[cz]; if(!e.first++) e.second=s.name+"  | "+lg.substr(0,200); glDeleteShader(o); }
  }
  printf("COMPILE VS: %d ok / %d fallo (de %d)\nCOMPILE PS: %d ok / %d fallo (de %d)\n",ok[0],bad[0],ok[0]+bad[0],ok[1],bad[1],ok[1]+bad[1]);
  std::vector<std::pair<int,std::string>> v; for(auto&e:causes) v.push_back({e.second.first,e.first}); std::sort(v.rbegin(),v.rend());
  for(size_t i=0;i<v.size()&&(int)i<maxlogs;i++) printf("%5d  %s\n       ej: %s\n",v[i].first,v[i].second.c_str(),causes[v[i].second].second.c_str());
  // enlace: parejas por nombre base
  int lp=0,lok=0; std::map<std::string,std::pair<int,std::string>> lc;
  for(auto&e:vsO){ auto it=psO.find(e.first); if(it==psO.end()) continue; lp++; GLuint pg=glCreateProgram(); glAttachShader(pg,e.second); glAttachShader(pg,it->second); glLinkProgram(pg); GLint st; glGetProgramiv(pg,GL_LINK_STATUS,&st);
    if(st) lok++; else { std::string lg=getlog(pg,true); std::string cz=cause(lg.empty()?"(sin log)":("ERROR: "+lg)); auto&x=lc[cz]; if(!x.first++) x.second=e.first+" | "+lg.substr(0,200); }
    glDeleteProgram(pg); }
  printf("LINK parejas vs+ps (mismo nombre base): %d probadas, %d ok, %d fallo\n",lp,lok,lp-lok);
  v.clear(); for(auto&e:lc) v.push_back({e.second.first,e.first}); std::sort(v.rbegin(),v.rend());
  for(size_t i=0;i<v.size()&&(int)i<maxlogs;i++) printf("%5d  %s\n       ej: %s\n",v[i].first,v[i].first?v[i].second.c_str():"",lc[v[i].second].second.c_str());
  return 0; }
