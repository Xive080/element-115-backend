// ms2glsl: D3D9 SM3 bytecode (*.vs/*.ps) -> GLSL ES 3.00 via MojoShader (perfil glsles3).
// uso: ms2glsl <dir_in> <pack_out> [dir_glsl_out]
// pack: repetido { u8 kind('v'|'p'), u32 namelen, name, u32 srclen, src, u32 nattr, [u32 usage,u32 index,u32 len,name]... }
#include "mojoshader.h"
#include <dirent.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
static std::vector<unsigned char> rd(const std::string &p){ std::vector<unsigned char> v; FILE*f=fopen(p.c_str(),"rb"); if(!f) return v; fseek(f,0,SEEK_END); v.resize(ftell(f)); fseek(f,0,SEEK_SET); fread(v.data(),1,v.size(),f); fclose(f); return v; }
static void w32(FILE*f,unsigned v){ fwrite(&v,4,1,f); }
int main(int argc,char**argv){
  if(argc<3) return 1; std::string in=argv[1]; const char*glslDir=argc>3?argv[3]:0;
  std::vector<std::string> files; DIR*d=opendir(in.c_str()); dirent*e;
  while((e=readdir(d))){ std::string n=e->d_name; if(n.size()>3&&(n.substr(n.size()-3)==".vs"||n.substr(n.size()-3)==".ps")) files.push_back(n); } closedir(d);
  std::sort(files.begin(),files.end());
  FILE*pk=fopen(argv[2],"wb"); int ok[2]={0,0},bad[2]={0,0},tot[2]={0,0},sm[2][2]={{0,0},{0,0}}; std::map<std::string,std::vector<std::string>> causes;
  size_t glslBytes=0;
  for(auto&n:files){
    bool vs=n.substr(n.size()-3)==".vs"; int k=vs?0:1; tot[k]++;
    auto b=rd(in+"/"+n);
    // validacion basica del bytecode: version token y END (0x0000FFFF)
    unsigned ver=b.size()>=4?*(unsigned*)b.data():0; bool endok=b.size()>=8&&*(unsigned*)(b.data()+b.size()-4)==0x0000FFFF;
    if(!endok){ bad[k]++; causes["bytecode sin END token (tamano?)"].push_back(n); continue; }
    const MOJOSHADER_parseData*pd=MOJOSHADER_parse("glsles3","main",b.data(),(unsigned)b.size(),0,0,0,0,0,0,0);
    if(pd->error_count>0||!pd->output){
      bad[k]++; std::string m=pd->error_count>0?pd->errors[0].error:"sin salida"; 
      // normaliza: quita numeros/identificadores concretos
      std::string key; for(char c:m){ key+=(c>='0'&&c<='9')?'#':c; }
      causes[key].push_back(n);
      MOJOSHADER_freeParseData(pd); continue; }
    ok[k]++; 
    fputc(vs?'v':'p',pk); w32(pk,n.size()); fwrite(n.data(),1,n.size(),pk); w32(pk,pd->output_len); fwrite(pd->output,1,pd->output_len,pk);
    w32(pk,pd->attribute_count); for(int i=0;i<pd->attribute_count;i++){ w32(pk,pd->attributes[i].usage); w32(pk,pd->attributes[i].index); const char*nm=pd->attributes[i].name?pd->attributes[i].name:""; w32(pk,strlen(nm)); fwrite(nm,1,strlen(nm),pk);} 
    glslBytes+=pd->output_len;
    if(glslDir){ std::string o=std::string(glslDir)+"/"+n+".glsl"; FILE*f=fopen(o.c_str(),"wb"); if(f){ fwrite(pd->output,1,pd->output_len,f); fclose(f);} }
    MOJOSHADER_freeParseData(pd);
  }
  fclose(pk);
  printf("VS: total %d traducidos %d fallos %d\nPS: total %d traducidos %d fallos %d\nGLSL total %.1f MB\n",tot[0],ok[0],bad[0],tot[1],ok[1],bad[1],glslBytes/1048576.0);
  std::vector<std::pair<size_t,std::string>> v; for(auto&c:causes) v.push_back({c.second.size(),c.first}); std::sort(v.rbegin(),v.rend());
  for(auto&p:v){ printf("%5zu  %s   ej: %s\n",p.first,p.second.c_str(),causes[p.second][0].c_str()); }
}
