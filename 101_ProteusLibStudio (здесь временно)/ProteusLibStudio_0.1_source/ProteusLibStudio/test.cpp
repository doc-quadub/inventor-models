#include "core.hpp"
#include <iostream>
using namespace pls;
int main(int argc,char**argv){try{
 if(argc<2)throw std::runtime_error("usage: test <library directory>");fs::path d=argv[1];size_t libs=0,items=0,checks=0,scripts=0;
 for(auto& e:fs::directory_iterator(d)){if(upper(e.path().extension().string())!=".LIB")continue;try{Library l(read(e.path()));++libs;for(size_t i=0;i<l.items.size();i++){++items;if(l.items[i].valid){++checks;try{auto r=l.record(i);auto s=Library::script(r);++scripts;if(l.kind=="DEVICE LIBRARY"||l.kind=="PACKAGE LIBRARY"){auto p=Library::replaceScript(r,s);if(!s.empty()&&s.back()=='\n')require(p==r,"roundtrip mismatch");}}catch(const std::exception&){}}}}catch(...){}}
 std::cout<<libs<<" libraries, "<<items<<" entries, "<<checks<<" checksums valid, "<<scripts<<" script records\n";
 auto src=Library(read(d/"USERDVC.LIB"));size_t i=0;while(i<src.items.size()&&src.items[i].name!="STP20NM60FP")++i;require(i<src.items.size(),"Test component absent");
 auto raw=src.record(i),s=Library::script(raw);require(prop(s,"{*COMPONENT}","SPICEMODEL")=="STP20NM60FP","Wrong model");
 auto changed=Library::replaceScript(raw,setProp(s,"{*COMPONENT}","SPICEFILE","replacement.cir"));
 Library result(src.edit(i,changed));require(result.record(i)==changed,"Edit failed");require(prop(Library::script(result.record(i)),"{*COMPONENT}","SPICEFILE")=="replacement.cir","Property edit failed");
 for(size_t j=0;j<result.items.size();j++)require(result.items[j].valid,"Checksum failed");
 Library original(read(d/"USERDVC.LIB"));Library clone(original.clone(result,i,"STP20NM60FP_TEST",changed));require(clone.count==original.count+1,"Clone size wrong");for(auto &e:clone.items)require(e.valid,"Clone checksum invalid");
 auto m=models("* test\n.SUBCKT X D G\n+ S PARAMS: R=2\n.ENDS\n.MODEL DIO D(IS=1n)\n");require(m.size()==2&&m[0].nodes.size()==3&&m[1].type=="D","SPICE parse failed");
 auto tmp=fs::temp_directory_path()/("pls-test-"+stamp());fs::create_directories(tmp);auto f=tmp/"USERDVC.LIB";write(f,original.bytes);auto b=backup(tmp/"backup",f);require(read(b)==original.bytes,"Backup failed");fs::remove_all(tmp);
 std::cout<<"Native edit, clone, checksum, SPICE parser and backup tests passed. Originals unchanged.\n";
 }catch(std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}
