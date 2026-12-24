#pragma once
#include <ostream>
#include <string>
#include <vector>
#include <cstdint>
#include <algorithm>
namespace sheet {
using std::string;
using std::to_string;
using Values=std::vector<std::wstring>;
// Store a small OOXML package without an external compression runtime.
struct Archive {
 std::ostream& out;
 string directory;
 unsigned count=0;
 static string word(unsigned x){return {char(x),char(x>>8)};}
 static string dword(unsigned x){return word(x)+word(x>>16);}
 void entry(const string& name,const string& data){
  uint32_t crc=~0u;
  for(unsigned char c:data){
   crc^=c;
   for(int i=0;i<8;i++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
  }
  string size=dword(unsigned(data.size()));
  string common=word(20)+word(0)+word(0)+word(0)+word(33)+dword(~crc)+size+size+word(unsigned(name.size()))+word(0);
  directory+="PK\1\2"+word(20)+common+string(10,0)+dword(unsigned(out.tellp()))+name;
  out<<"PK\3\4"<<common<<name<<data;
  ++count;
 }
 void finish(){
  auto pos=unsigned(out.tellp());
  out<<directory<<"PK\5\6"<<dword(0)<<word(count)<<word(count)<<dword(unsigned(directory.size()))<<dword(pos)<<word(0);
 }
};
inline void write(std::ostream& out,const Values& v,unsigned cols,bool xlsx,bool csv){
 if(!xlsx){
  for(size_t i=0;i<v.size();i++){
   if(i%cols)out.put(csv?',':'\t');
   for(auto c:v[i])out.put(char(c));
   if(i%cols==cols-1||i+1==v.size()){
    if(csv)for(size_t j=(i%cols)+1;j<cols;j++)out.put(',');
    out<<"\r\n";
   }
  }
  return;
 }
 Archive zip{out};
 zip.entry("[Content_Types].xml",R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/></Types>)");
 zip.entry("_rels/.rels",R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)");
 zip.entry("xl/workbook.xml",R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="SeedDesk" sheetId="1" r:id="rId1"/></sheets></workbook>)");
 zip.entry("xl/_rels/workbook.xml.rels",R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/></Relationships>)");
 size_t width=12;
 for(auto& s:v)width=std::max(width,s.size()+3);
 string xml=R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><cols><col min="1" max=")"+to_string(cols)+"\" width=\""+to_string(width)+"\" customWidth=\"1\"/></cols><sheetData>";
 // Input contains only internally formatted signed decimal numbers.
 for(size_t i=0;i<v.size();i++){
  string row=to_string(i/cols+1),n;
  for(auto c:v[i])n+=char(c);
  if(i%cols==0)xml+="<row r=\""+row+"\">";
  xml+="<c r=\""+string(1,char('A'+i%cols))+row+"\"";
  if(n.find('.')!=string::npos||n.size()-(n[0]=='-')>15)xml+=" t=\"inlineStr\"><is><t>"+n+"</t></is></c>";
  else xml+="><v>"+n+"</v></c>";
  if(i%cols==cols-1||i+1==v.size())xml+="</row>";
 }
 zip.entry("xl/worksheets/sheet1.xml",xml+"</sheetData></worksheet>");
 zip.finish();
}
}
