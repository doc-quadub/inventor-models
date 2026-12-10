#pragma once
#include <algorithm>
#include <cmath>
#include <locale>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
namespace pls {
namespace fs=std::filesystem;
using Bytes=std::string;
inline void require(bool ok,const char* msg){if(!ok)throw std::runtime_error(msg);}
inline Bytes read(const fs::path& p){std::ifstream f(p,std::ios::binary|std::ios::ate);require(bool(f),"Cannot open file");auto n=f.tellg();require(n>=0&&n<=512*1024*1024,"Invalid file size");Bytes s(size_t(n),0);f.seekg(0);f.read(s.data(),n);require(bool(f),"Cannot read file");return s;}
inline void write(const fs::path& p,const Bytes& s){std::ofstream f(p,std::ios::binary|std::ios::trunc);require(bool(f),"Cannot create file");f.write(s.data(),s.size());f.flush();require(bool(f),"Cannot write file");}
inline uint32_t u32(const Bytes& s,size_t p){require(p<=s.size()&&s.size()-p>=4,"Truncated DWORD");return uint32_t(uint8_t(s[p]))|(uint32_t(uint8_t(s[p+1]))<<8)|(uint32_t(uint8_t(s[p+2]))<<16)|(uint32_t(uint8_t(s[p+3]))<<24);}
inline void put32(Bytes& s,size_t p,uint32_t n){require(p<=s.size()&&s.size()-p>=4,"Truncated DWORD");for(int i=0;i<4;i++)s[p+i]=char(n>>(8*i));}
inline unsigned sum16(const Bytes& s){unsigned n=0;for(unsigned char c:s)n+=c;return n&65535;}
inline std::string upper(std::string s){for(char& c:s)if(c>='a'&&c<='z')c-=32;return s;}
inline std::string trim(std::string s){auto p=s.find_first_not_of(" \t\r\n");if(p==s.npos)return {};return s.substr(p,s.find_last_not_of(" \t\r\n")-p+1);}
inline std::vector<std::string> split(const std::string& s,char c){std::vector<std::string> v;std::istringstream in(s);std::string l;while(std::getline(in,l,c))v.push_back(l);return v;}
inline std::string normalize(std::string s){s.erase(std::remove(s.begin(),s.end(),'\r'),s.end());return s;}
inline bool cleanName(const std::string& s){return !s.empty()&&s.size()<64&&std::all_of(s.begin(),s.end(),[](unsigned char c){return c>=32&&c<=126&&c!='{'&&c!='}'&&c!='"'&&c!='*'&&c!='?'&&c!='/'&&c!='\\';});}
struct Item{std::string name;size_t slot,offset,length;bool valid;};
struct Library {
 Bytes bytes;std::string kind;uint32_t capacity,count;std::vector<Item> items;
 explicit Library(Bytes s):bytes(std::move(s)){
  require(bytes.size()>=32,"Short library");kind=bytes.substr(0,14);
  require(kind=="DEVICE LIBRARY"||bytes.substr(0,15)=="PACKAGE LIBRARY"||kind=="SYMBOL LIBRARY","Not a recognized Proteus file");
  if(bytes.substr(0,15)=="PACKAGE LIBRARY")kind="PACKAGE LIBRARY";
  capacity=u32(bytes,20);count=u32(bytes,24);
  require((u32(bytes,16)&65535)==400&&capacity<=1000000&&count<=capacity&&32ull+80ull*capacity<=bytes.size(),"Unsupported directory format");
  for(size_t i=0;i<count;i++){size_t k=32+80*i;auto name=bytes.substr(k,64);auto z=name.find('\0');if(z!=name.npos)name.resize(z);size_t p=u32(bytes,k+64);size_t n=0;bool ok=false;
   if(p>=32ull+80ull*capacity&&p+4<=bytes.size()){n=u32(bytes,p);if(n>=8&&n<=bytes.size()-p){unsigned c=uint8_t(bytes[k+72])|(unsigned(uint8_t(bytes[k+73]))<<8);ok=c==sum16(bytes.substr(p,n));}}
   items.push_back({name,k,p,n,ok});
  }
 }
 const Item& at(size_t i)const{require(i<items.size(),"Select an item");return items[i];}
 Bytes record(size_t i)const{auto& e=at(i);require(e.valid,"Record checksum or bounds invalid");return bytes.substr(e.offset,e.length);}
 static std::string script(const Bytes& r){auto p=u32(r,4);require(p>=8&&p+4ull<=r.size(),"Unsupported script offset");auto n=u32(r,p);require(n>=1&&p+4ull+n==r.size()&&r.back()==0,"Unsupported script length");auto s=r.substr(p+4,n-1);require(s.find('\0')==s.npos,"Embedded binary script");return s;}
 static Bytes replaceScript(Bytes r,std::string s){auto old=script(r);s=normalize(s);if(s==old)return r;require(s.find('\0')==s.npos&&s.size()<4*1024*1024,"Invalid script");if(!s.empty()&&s.back()!='\n')s+='\n';auto p=u32(r,4);r.resize(p+4);put32(r,p,uint32_t(s.size()+1));r+=s;r+='\0';put32(r,0,uint32_t(r.size()));return r;}
 void updateIndex(size_t k,const Bytes& r){require(bytes.size()+r.size()<UINT32_MAX,"Library too big");put32(bytes,k+64,uint32_t(bytes.size()));auto c=sum16(r);bytes[k+72]=char(c);bytes[k+73]=char(c>>8);bytes+=r;}
 Bytes edit(size_t i,const Bytes& r){auto e=at(i);require(e.valid&&u32(r,0)==r.size(),"Invalid record");updateIndex(e.slot,r);return bytes;}
 Bytes clone(const Library& from,size_t i,const std::string& name,const Bytes& r){
  require(kind==from.kind&&cleanName(name)&&from.at(i).valid&&u32(r,0)==r.size(),"Invalid clone");
  // Non-empty built-in special slots are not supported as a write target.
  require(count<capacity,"Directory full; create a new user library in Proteus");
  require(std::all_of(items.begin(),items.end(),[](const Item&e){return e.valid&&!e.name.empty();}),"Unsupported target directory");
  size_t pos=0;while(pos<items.size()&&upper(items[pos].name)<upper(name))++pos;
  require(pos==items.size()||upper(items[pos].name)!=upper(name),"Name already exists");
  size_t k=32+80*pos,end=32+80*count;Bytes entry=from.bytes.substr(from.at(i).slot,80);
  entry.replace(0,64,Bytes(64,0));entry.replace(0,name.size(),name);bytes.replace(k,end-k+80,entry+bytes.substr(k,end-k));put32(bytes,24,count+1);updateIndex(k,r);return bytes;
 }
};
inline std::string prop(const std::string& script,const std::string& section,const std::string& key){bool active=false;for(auto l:split(script,'\n')){if(l.rfind("{*",0)==0||l.rfind("*PINOUT",0)==0){active=l==section;continue;}if(!active)continue;auto t=l;if(!t.empty()&&t.front()=='{'&&t.back()=='}')t=t.substr(1,t.size()-2);if(t.rfind(key+"=",0)==0)return t.substr(key.size()+1);}return {};}
inline std::string setProp(std::string script,const std::string& section,const std::string& key,const std::string& val,bool braces=true){
 require(val.find_first_of("\r\n{}")==val.npos,"Invalid property value");auto ls=split(normalize(script),'\n');bool active=false,found=false,sectionSeen=false;std::string out;auto v=(braces?"{":"")+key+"="+val+(braces?"}":"");
 for(auto& l:ls){if(l.rfind("{*",0)==0||l.rfind("*PINOUT",0)==0){if(active&&!found&&!val.empty()){out+=v+"\n";found=true;}active=l==section;if(active)sectionSeen=true;}
 auto t=l;if(!t.empty()&&t.front()=='{'&&t.back()=='}')t=t.substr(1,t.size()-2);
 if(active&&t.rfind(key+"=",0)==0){if(!found&&!val.empty())out+=v+"\n";found=true;continue;}out+=l+"\n";}
 if(active&&!found&&!val.empty())out+=v+"\n";if(!sectionSeen&&!val.empty())out+=section+"\n"+v+"\n";return out;
}
struct Model{std::string name,type;std::vector<std::string> nodes;};
inline std::vector<Model> models(std::string s){require(s.find('\0')==s.npos,"Binary model is not a text SPICE model");std::vector<Model> a;std::vector<std::string> lines;for(auto l:split(normalize(s),'\n')){l=trim(l);if(l.empty()||l[0]=='*')continue;if(l[0]=='+'&&!lines.empty())lines.back()+=" "+l.substr(1);else lines.push_back(l);}for(auto& l:lines){std::istringstream in(l);std::string tag,n,t;in>>tag>>n;tag=upper(tag);if(n.empty())continue;if(tag==".SUBCKT"){Model m{n,"SUBCKT",{}};while(in>>t){if(t.find('=')!=t.npos||upper(t)=="PARAMS:")break;m.nodes.push_back(t);}a.push_back(m);}else if(tag==".MODEL"){in>>t;auto p=t.find('(');if(p!=t.npos)t.resize(p);a.push_back({n,upper(t),{}});}}return a;}
inline std::string stamp(){auto t=std::chrono::system_clock::now().time_since_epoch();return std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(t).count());}
inline fs::path backup(const fs::path& root,const fs::path& target){auto dir=root/stamp();for(int i=0;fs::exists(dir);i++)dir=root/(stamp()+"-"+std::to_string(i));fs::create_directories(dir);auto dest=dir/target.filename();fs::copy_file(target,dest);require(read(dest)==read(target),"Backup verification failed");return dest;}
}
namespace pls {
struct Geo {std::string kind,name,style;size_t pos;int32_t x,y,x2,y2;};
inline std::vector<Geo> geometry(const Bytes&r){
 // Layout observed in version 400 package records of this Proteus release.
 auto scriptPos=u32(r,4);require(r.size()>=44&&scriptPos<=r.size()&&u32(r,32)<100000,"Unsupported package geometry");size_t end=28ull+u32(r,28);require(end>=40&&end<=scriptPos,"Unsupported graphic section");
 std::vector<Geo> out;size_t p=40;
 for(size_t i=0;i<u32(r,32);i++){require(p+8<=end,"Graphic record out of bounds");auto n=u32(r,p);require(n>=8&&n<=end-p,"Invalid graphic size");if((n==58||n==62)&&r.substr(p+34,8)==std::string("DEFAULT\0",8)){size_t c=p+42;out.push_back({n==58?"LINE":"RECT",std::to_string(i+1),"",c,(int32_t)u32(r,c),(int32_t)u32(r,c+4),(int32_t)u32(r,c+8),(int32_t)u32(r,c+12)});}p+=n;}
 require(p==end,"Unsupported object section");
 auto n=u32(r,12);require(n<=4096,"Too many pads");if(!n)return out;
 auto style=r.find(";PAD STYLES",end);require(style!=std::string::npos&&style>=end+4&&style<scriptPos,"No pad style block");auto padEnd=style-4;auto sty=split(r.substr(style,scriptPos-style),'\n');std::map<std::string,bool> names;for(auto& l:sty){auto t=split(l,',');if(t.size()>2)names[t[0]]=true;}
 std::vector<Geo> best;int candidates=0;
 for(size_t extra: {0u,4u})for(size_t start=end;start+36<=padEnd&&start<end+1024;start++){size_t q=start;std::vector<Geo> a;bool ok=true;for(size_t i=0;i<n;i++){if(q+37+extra>padEnd){ok=false;break;}auto hdr=u32(r,q);if(hdr!=0&&hdr!=0x8000ffff){ok=false;break;}auto name=r.substr(q+28+extra,8);auto z=name.find('\0');if(z==name.npos||z==0){ok=false;break;}name.resize(z);auto e=r.find('\0',q+36+extra);if(e==r.npos||e>=padEnd||e-q>128){ok=false;break;}auto st=r.substr(q+36+extra,e-q-36-extra);if(!names.count(st)){ok=false;break;}a.push_back({"PAD",name,st,q+4+extra,(int32_t)u32(r,q+4+extra),(int32_t)u32(r,q+8+extra),0,0});q=e+1;}if(ok&&q==padEnd){++candidates;best=std::move(a);}}
 require(candidates==1,"Unknown or ambiguous pad layout");out.insert(out.end(),best.begin(),best.end());return out;
}
}
namespace pls {
inline std::string styleBlock(const Bytes& r){auto end=u32(r,4);auto p=r.find(";PAD STYLES",28ull+u32(r,28));require(p!=r.npos&&p>=4&&p<=end&&p-4+u32(r,p-4)==end,"Unsupported style block");return r.substr(p,end-p);}
inline Bytes replaceStyleBlock(Bytes r,std::string s){auto orig=styleBlock(r);if(s==orig)return r;require(s.rfind(";PAD STYLES",0)==0&&s.find(";TRACE STYLES")!=s.npos&&s.find('\0')==s.npos&&s.size()<1024*1024,"Invalid style block");if(s.back()!='\n')s+='\n';auto oldNames=split(orig,'\n'),newNames=split(s,'\n');require(oldNames.size()==newNames.size(),"Do not add or remove style rows");for(size_t i=0;i<oldNames.size();i++){auto a=split(oldNames[i],','),b=split(newNames[i],',');require(a.size()==b.size()&&(a.size()<3?a==b:a[0]==b[0]&&a[1]==b[1]),"Do not change style names or types");}
 auto oldEnd=u32(r,4);auto start=oldEnd-orig.size();r.replace(start,orig.size(),s);put32(r,start-4,uint32_t(s.size()+4));put32(r,4,uint32_t(start+s.size()));put32(r,0,uint32_t(r.size()));return r;}
inline std::string geoCSV(const std::vector<Geo>& gs){std::ostringstream o;o.imbue(std::locale::classic());o<<std::fixed<<std::setprecision(5);for(auto&g:gs)o<<g.kind<<","<<g.name<<","<<g.x/100000.0<<","<<g.y/100000.0<<","<<g.x2/100000.0<<","<<g.y2/100000.0<<","<<g.style<<"\n";return o.str();}
inline int32_t coord(const std::string&s){std::istringstream i(s);i.imbue(std::locale::classic());double v;char c;require(bool(i>>v)&&!(i>>c)&&std::isfinite(v)&&std::abs(v)<10000,"Invalid coordinate (mm)");return int32_t(std::llround(v*100000));}
inline Bytes editGeometry(Bytes r,const std::string& csv){auto gs=geometry(r);auto ls=split(normalize(csv),'\n');require(ls.size()==gs.size(),"Do not add or remove geometry rows");for(size_t i=0;i<gs.size();i++){auto a=split(ls[i]+",END",',');auto&g=gs[i];require(a.size()==8&&a[0]==g.kind&&a[1]==g.name&&a[6]==g.style,"Keep object names and style identifiers");put32(r,g.pos,uint32_t(coord(a[2])));put32(r,g.pos+4,uint32_t(coord(a[3])));if(g.kind!="PAD"){put32(r,g.pos+8,uint32_t(coord(a[4])));put32(r,g.pos+12,uint32_t(coord(a[5])));}}return r;}
}
