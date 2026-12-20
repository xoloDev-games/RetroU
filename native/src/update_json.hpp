#pragma once
#include <cctype>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// Bounded JSON reader for the public GitHub release response. No dependencies.
namespace retrou::update::json {
struct Value {
    enum Kind { Null, Bool, Number, String, Object, Array } kind = Null;
    std::string text;
    std::map<std::string, Value> object;
    std::vector<Value> array;
    const Value &at(const std::string &key) const {
        const auto it = object.find(key);
        if (kind != Object || it == object.end()) throw std::runtime_error("JSON incompleto");
        return it->second;
    }
    std::string str() const { if (kind != String) throw std::runtime_error("JSON: texto esperado"); return text; }
    bool boolean() const { if (kind != Bool) throw std::runtime_error("JSON: booleano esperado"); return text == "true"; }
};
class Reader {
    const std::string &s; size_t i = 0, nodes = 0;
    [[noreturn]] void fail() { throw std::runtime_error("Respuesta JSON invalida"); }
    void ws() { while (i < s.size() && (s[i]==' ' || s[i]=='\r' || s[i]=='\n' || s[i]=='\t')) ++i; }
    unsigned hex() {
        unsigned n=0;
        for(int k=0;k<4;++k) {
            if(i>=s.size()) fail(); char c=s[i++];
            unsigned v=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:16;
            if(v>15) fail(); n=n*16+v;
        }
        return n;
    }
    std::string string() {
        if(i>=s.size()||s[i++]!='"') fail(); std::string out;
        while(i<s.size()) {
            unsigned c=static_cast<unsigned char>(s[i++]);
            if(c=='"') return out;
            if(c<32) fail();
            if(c!='\\') {out+=char(c);continue;}
            if(i>=s.size()) fail(); char e=s[i++];
            if(e=='"'||e=='\\'||e=='/') out+=e;
            else if(e=='n')out+='\n'; else if(e=='r')out+='\r'; else if(e=='t')out+='\t';
            else if(e=='b')out+='\b'; else if(e=='f')out+='\f';
            else if(e=='u') {
                unsigned u=hex();
                if(u>=0xd800&&u<=0xdbff) {
                    if(i+2>s.size()||s[i++]!='\\'||s[i++]!='u') fail();
                    unsigned lo=hex(); if(lo<0xdc00||lo>0xdfff) fail();
                    u=0x10000+((u-0xd800)<<10)+(lo-0xdc00);
                } else if(u>=0xdc00&&u<=0xdfff) fail();
                if(u<128)out+=char(u);
                else if(u<2048){out+=char(0xc0|(u>>6));out+=char(0x80|(u&63));}
                else if(u<65536){out+=char(0xe0|(u>>12));out+=char(0x80|((u>>6)&63));out+=char(0x80|(u&63));}
                else {out+=char(0xf0|(u>>18));out+=char(0x80|((u>>12)&63));out+=char(0x80|((u>>6)&63));out+=char(0x80|(u&63));}
            } else fail();
        }
        fail();
    }
    Value value(unsigned depth) {
        ws(); if(depth>32||++nodes>20000||i>=s.size()) fail(); Value v;
        char c=s[i];
        if(c=='"'){v.kind=Value::String;v.text=string();return v;}
        if(c=='{'||c=='[') {
            bool obj=c=='{';v.kind=obj?Value::Object:Value::Array;++i;ws();
            if(i<s.size()&&s[i]==(obj?'}':']')){++i;return v;}
            for(;;) {
                ws(); std::string key;
                if(obj){key=string();ws();if(i>=s.size()||s[i++]!=':')fail();}
                auto child=value(depth+1);
                if(obj){if(!v.object.emplace(key,std::move(child)).second)fail();}
                else v.array.push_back(std::move(child));
                ws();if(i>=s.size())fail();c=s[i++];
                if(c==(obj?'}':']'))return v;
                if(c!=',')fail();
            }
        }
        for(const char *literal:{"true","false","null"}) {
            std::string word=literal;
            if(s.compare(i,word.size(),word)==0){i+=word.size();v.kind=word=="null"?Value::Null:Value::Bool;v.text=word;return v;}
        }
        size_t start=i;
        if(s[i]=='-')++i;
        if(i>=s.size()||!std::isdigit(static_cast<unsigned char>(s[i])))fail();
        if(s[i]=='0')++i;else while(i<s.size()&&std::isdigit(static_cast<unsigned char>(s[i])))++i;
        if(i<s.size()&&s[i]=='.'){++i;size_t first=i;while(i<s.size()&&std::isdigit(static_cast<unsigned char>(s[i])))++i;if(i==first)fail();}
        if(i<s.size()&&(s[i]=='e'||s[i]=='E')){++i;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))++i;size_t first=i;while(i<s.size()&&std::isdigit(static_cast<unsigned char>(s[i])))++i;if(i==first)fail();}
        v.kind=Value::Number;v.text=s.substr(start,i-start);return v;
    }
public:
    explicit Reader(const std::string &input):s(input){}
    Value read(){if(s.size()>1024*1024)fail();auto v=value(0);ws();if(i!=s.size())fail();return v;}
};
}
