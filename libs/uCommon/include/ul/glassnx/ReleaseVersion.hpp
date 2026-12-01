#pragma once
#include <array>
#include <string>
namespace ul::glassnx {
    using ReleaseVersion=std::array<unsigned,3>;
    inline bool ParseReleaseVersion(const std::string &s,ReleaseVersion &out){
        ReleaseVersion v{};size_t pos=0;
        for(size_t i=0;i<3;++i){
            if(pos>=s.size()||s[pos]<'0'||s[pos]>'9')return false;
            const auto start=pos;
            unsigned value=0;
            while(pos<s.size()&&s[pos]>='0'&&s[pos]<='9'){
                value=value*10+unsigned(s[pos++]-'0');
                if(value>9999)return false;
            }
            if(pos-start>1&&s[start]=='0')return false;
            v[i]=value;
            if(pos==s.size()){if(i==0)return false;out=v;return true;}
            if(i==2||s[pos++]!='.')return false;
        }
        return false;
    }
    inline bool ParseReleaseTag(const std::string &tag,ReleaseVersion &out){
        return tag.rfind("GlassNX-v",0)==0&&ParseReleaseVersion(tag.substr(9),out);
    }
    inline bool ParseReleaseChecksum(const std::string &body,const std::string &file,std::string &hex){
        auto line=body;
        if(!line.empty()&&line.back()=='\n')line.pop_back();
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line.size()!=66+file.size()||line.substr(66)!=file||line[64]!=' '||(line[65]!=' '&&line[65]!='*'))return false;
        std::string h=line.substr(0,64);
        for(auto &c:h){if(c>='A'&&c<='F')c=char(c-'A'+'a');if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;}
        hex=h;return true;
    }
}
